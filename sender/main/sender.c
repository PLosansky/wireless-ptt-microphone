#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "driver/usb_serial_jtag.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_attr.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "mbedtls/md.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "protocol.h"
#include "hardware.h"
#include "ptt_buttons.h"
#if RGB_LED && LED_PIN >= 0
#include "led_strip.h"
#endif
#if CONFIG_IDF_TARGET_ESP32S3
#include "driver/rtc_io.h"
#endif

#define CHANNEL 6
typedef struct { uint32_t version; uint8_t mac[6],key[16]; } peer_t;
typedef struct { uint8_t mac[6],data[250]; int len; } message_t;
static peer_t peer;
static nvs_handle_t nvs;
static QueueHandle_t rx;
static SemaphoreHandle_t sent;
static volatile bool tx_ok;
static bool paired,pairing,offered,active,start_ack,stop_ack,stopping,tone,test_drop;
static bool i2s_on,boot_triggered;
static ptt_buttons_t buttons;
static uint8_t stream_button=1;
static int64_t paired_at,reachable_at,error_until;
#if PTT_COUNT == 2
static int64_t next_probe;
#endif
static uint32_t probe_seq;
static volatile uint32_t radio_rx,radio_drop,radio_size;
static uint32_t radio_header,radio_peer,radio_auth;
static fp_header_t last_reply;
static i2s_chan_handle_t mic;
static uint32_t session,seq,audio_index,control_seq,ack_seq,tx_count,tx_fail;
static uint32_t tx_slow,tx_max_ms;
static int64_t pair_end,next_pair,heartbeat,stop_deadline,awake_until,test_until;
static int64_t boot_since,warm_until,last_ack,next_tone;
static int64_t service_until;
static int64_t pair_retry_at;
static uint32_t mic_frames,mic_nonzero[2],mic_peak[2],mic_errors;
static int64_t mic_report_at;
RTC_DATA_ATTR static bool mic_warmed;
static const uint8_t broadcast[6]={255,255,255,255,255,255};
static int64_t now_ms(void) {return esp_timer_get_time()/1000;}
#if RGB_LED && LED_PIN >= 0
static led_strip_handle_t strip;
#endif
static void led_rgb(unsigned r,unsigned g,unsigned b) {
#if LED_PIN >= 0
#if RGB_LED
 static unsigned previous=0xFFFFFFFF;
 unsigned value=(r<<16)|(g<<8)|b;
 if(value==previous)return;
 ESP_ERROR_CHECK(led_strip_set_pixel(strip,0,r,g,b));ESP_ERROR_CHECK(led_strip_refresh(strip));previous=value;
#else
 gpio_set_level(LED_PIN,(r||g||b)?1:0);
#endif
#endif
}
static void led(bool on) {
#if RGB_LED
 led_rgb(0,on?LED_BRIGHTNESS:0,0);
#else
 led_rgb(on?1:0,0,0);
#endif
}
static uint8_t read_buttons(void) {
 uint8_t bits=!gpio_get_level(PTT_PIN);
#if PTT_COUNT == 2
 if(!gpio_get_level(PTT2_PIN))bits|=2;
#endif
 return bits;
}
static void status_led(int64_t now) {
#if RGB_LED
 if(pairing)led_rgb(0,0,(now/250)%2?LED_BRIGHTNESS:0);
 else if(now<error_until)led_rgb(LED_BRIGHTNESS,0,0);
 else if(active) {
   if(!start_ack && now-last_ack<400)led_rgb(LED_BRIGHTNESS/2,LED_BRIGHTNESS/3,0);
   else if(!start_ack || now-last_ack>=400)led_rgb(LED_BRIGHTNESS,0,0);
   else if(tone||now>=warm_until)led(true);
   else led(false);
 } else if(now<paired_at)led(true);
 else if(!paired)led_rgb(LED_BRIGHTNESS/2,LED_BRIGHTNESS/3,0);
 else if(reachable_at && now-reachable_at<1500)led_rgb(0,0,LED_BRIGHTNESS/8);
 else if(now<1000)led_rgb((now/250)%2?LED_BRIGHTNESS/2:0,LED_BRIGHTNESS/3,0);
 else led_rgb(LED_BRIGHTNESS,0,0);
#else
 led(pairing?(now/200)%2:active&&start_ack&&now-last_ack<400&&(tone||now>=warm_until));
#endif
}
static void hmac(const void *buf,size_t len,uint8_t *out) {
 uint8_t digest[32];mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),peer.key,16,buf,len,digest);memcpy(out,digest,16);
}
static bool valid(message_t *m) {
 if(m->len<40) {radio_size++;return false;}
 if(memcmp(m->mac,peer.mac,6)) {radio_peer++;return false;}
 uint8_t expected[16];hmac(m->data,m->len-16,expected);unsigned diff=0;
 for(unsigned i=0;i<16;i++)diff|=expected[i]^m->data[m->len-16+i];
 if(diff)radio_auth++;
 return diff==0;
}
static void on_rx(const esp_now_recv_info_t *info,const uint8_t *data,int len) {
 radio_rx++;
 if(len<24||len>250) {radio_size++;return;}
 message_t m={.len=len};memcpy(m.mac,info->src_addr,6);memcpy(m.data,data,len);
 if(xQueueSend(rx,&m,0)!=pdTRUE)radio_drop++;
}
static void on_sent(const uint8_t *mac,esp_now_send_status_t result) {
 (void)mac;tx_ok=result==ESP_NOW_SEND_SUCCESS;xSemaphoreGive(sent);
}
static void add_peer(const uint8_t *mac,bool encrypt) {
 esp_now_peer_info_t p={.channel=CHANNEL,.ifidx=WIFI_IF_STA,.encrypt=encrypt};
 memcpy(p.peer_addr,mac,6);if(encrypt)memcpy(p.lmk,peer.key,16);
 ESP_ERROR_CHECK(esp_now_is_peer_exist(mac)?esp_now_mod_peer(&p):esp_now_add_peer(&p));
}
static bool send_packet(uint8_t type,bool held,const void *payload,uint16_t samples,bool auth,uint32_t sequence) {
 uint8_t version=1,flags=held;
#if PTT_COUNT == 2
 if(type==FP_PTT||type==FP_AUDIO||type==FP_PING) {
   version=2;flags=4|(held?1:0)|(held&&stream_button==2?2:0);
 }
#endif
 uint8_t data[250];fp_header_t h={.magic=FP_MAGIC,.version=version,.type=type,.flags=flags,
  .session=session,.sequence=sequence,.sample_index=audio_index,.samples=samples};
 memcpy(data,&h,24);size_t len=24+samples*2;
 if(samples)memcpy(data+24,payload,samples*2);
 if(auth) {hmac(data,len,data+len);len+=16;}
 xSemaphoreTake(sent,0);
 int64_t send_started=now_ms();
 esp_err_t e=esp_now_send(auth?peer.mac:broadcast,data,len);
 if(e!=ESP_OK) {tx_fail++;return false;}
 /* One outstanding send; never let a late callback be attributed to a new packet. */
 /* ESP-NOW does not promise a 100-ms callback deadline. Keep the same send
  * outstanding while waiting longer; the receiver's 400-ms failsafe is separate. */
 if(xSemaphoreTake(sent,pdMS_TO_TICKS(1000))!=pdTRUE) {
   printf("TX callback timeout; rebooting\n");fflush(stdout);esp_restart();
 }
 uint32_t elapsed=(uint32_t)(now_ms()-send_started);
 if(elapsed>tx_max_ms)tx_max_ms=elapsed;
 if(elapsed>100) {tx_slow++;printf("TX callback delayed %lu ms\n",(unsigned long)elapsed);}
 tx_count++;if(!tx_ok)tx_fail++;return tx_ok;
}
static void stop_mic(void) {
 if(i2s_on) {i2s_channel_disable(mic);i2s_on=false;}
}
static void begin_pair(void) {
 if(active||stopping)return;
 if(paired)add_peer(peer.mac,true);
 pairing=true;offered=paired;pair_end=now_ms()+30000;next_pair=0;
 pair_retry_at=paired?now_ms()+1200:0;
 session=esp_random();seq=0;audio_index=0;printf("PAIRING 30s\n");
}
static void receive(void) {
 message_t m;
 while(xQueueReceive(rx,&m,0)==pdTRUE) {
   fp_header_t h;memcpy(&h,m.data,24);
   last_reply=h;
   if(h.magic!=FP_MAGIC||(h.version!=1&&h.version!=2)||h.session!=session) {radio_header++;continue;}
   if(pairing && h.type==FP_OFFER && m.len==47 && m.data[46]==CHANNEL &&
      memcmp(m.mac,m.data+40,6)==0) {
     if(offered)continue;
     peer.version=1;memcpy(peer.mac,m.mac,6);memcpy(peer.key,m.data+24,16);
     add_peer(peer.mac,true);offered=true;next_pair=0;pair_retry_at=0;
     /* Persist candidate before confirmation so an ACK loss cannot lose the key. */
     ESP_ERROR_CHECK(nvs_set_blob(nvs,"peer",&peer,sizeof(peer)));ESP_ERROR_CHECK(nvs_commit(nvs));
     printf("PAIR offer received\n");continue;
   }
   if(!valid(&m))continue;
   if(pairing && h.type==FP_PAIRED) {
     paired=true;pairing=false;offered=false;awake_until=now_ms()+15000;paired_at=now_ms()+600;reachable_at=now_ms();
     printf("PAIRED %02x:%02x:%02x:%02x:%02x:%02x\n",peer.mac[0],peer.mac[1],peer.mac[2],peer.mac[3],peer.mac[4],peer.mac[5]);
   }
   if(h.type==FP_ACK && !active && !stopping && h.sequence==probe_seq && !(h.flags&1))reachable_at=now_ms();
   if(h.type==FP_ACK && h.sequence==control_seq && !!(h.flags&1)==!stopping) {
     ack_seq=h.sequence;last_ack=now_ms();reachable_at=last_ack;
     if(stopping)stop_ack=true;else start_ack=true;
   }
 }
}
static void begin_stream(bool use_tone) {
 if(!paired||pairing||active||stopping)return;
 session=esp_random();if(!session)session=1;
 stream_button=buttons.winner?buttons.winner:1;
 seq=1;audio_index=0;start_ack=false;active=true;tone=use_tone;test_drop=false;
 control_seq=seq++;heartbeat=now_ms();last_ack=heartbeat;
 if(!tone) {ESP_ERROR_CHECK(i2s_channel_enable(mic));i2s_on=true;warm_until=now_ms()+(mic_warmed?20:270);}
 next_tone=now_ms();send_packet(FP_PTT,true,NULL,0,true,control_seq);
 printf("PTT START session=%lu source=%s\n",(unsigned long)session,tone?"testtone":"INMP441");
}
static void begin_stop(void) {
 if(!active)return;
 stop_mic();active=false;stopping=true;stop_ack=false;
 control_seq=seq++;stop_deadline=now_ms()+300;heartbeat=0;
}
static void audio_tick(void) {
 if(!active)return;
 int16_t pcm[80];
 if(tone) {
   if(now_ms()<next_tone)return;
   next_tone+=5;if(next_tone<now_ms()-10)next_tone=now_ms()+5;
   static const int16_t wave[16]={0,1567,2896,3784,4096,3784,2896,1567,0,-1567,-2896,-3784,-4096,-3784,-2896,-1567};
   for(unsigned i=0;i<80;i++)pcm[i]=wave[(audio_index+i)%16];
 } else {
   int32_t stereo[160];size_t bytes=0;
   if(i2s_channel_read(mic,stereo,sizeof(stereo),&bytes,20)!=ESP_OK||bytes!=sizeof(stereo)) {mic_errors++;return;}
   if(now_ms()<warm_until)return;
   mic_warmed=true;
   mic_frames++;
   for(unsigned i=0;i<160;i++) {
     unsigned c=i%2;
     uint32_t magnitude=stereo[i]<0?(uint32_t)(-(int64_t)stereo[i]):(uint32_t)stereo[i];
     if(stereo[i])mic_nonzero[c]++;
     if(magnitude>mic_peak[c])mic_peak[c]=magnitude;
   }
   if(now_ms()>=mic_report_at) {
     printf("MIC frames=%lu left_peak=%lu right_peak=%lu left_nz=%lu right_nz=%lu errors=%lu\n",
       (unsigned long)mic_frames,(unsigned long)mic_peak[0],(unsigned long)mic_peak[1],
       (unsigned long)mic_nonzero[0],(unsigned long)mic_nonzero[1],(unsigned long)mic_errors);
     mic_report_at=now_ms()+1000;mic_peak[0]=mic_peak[1]=mic_nonzero[0]=mic_nonzero[1]=0;
   }
   /* 24-bit sample is left-aligned in the 32-bit I2S slot; unity gain to s16. */
   for(unsigned i=0;i<80;i++)pcm[i]=(int16_t)(stereo[2*i]>>16);
 }
 if(!start_ack)return;
 send_packet(FP_AUDIO,true,pcm,80,true,seq++);audio_index+=80;
}
static void sleep_now(void) {
 stop_mic();led(false);esp_wifi_stop();
 gpio_reset_pin(MIC_SCK);gpio_set_direction(MIC_SCK,GPIO_MODE_OUTPUT);gpio_set_level(MIC_SCK,0);
 gpio_reset_pin(MIC_WS);gpio_set_direction(MIC_WS,GPIO_MODE_OUTPUT);gpio_set_level(MIC_WS,0);
 gpio_hold_en(MIC_SCK);gpio_hold_en(MIC_WS);
#if LED_PIN >= 0
 gpio_hold_en(LED_PIN);
#endif
 gpio_deep_sleep_hold_en();
#if CONFIG_IDF_TARGET_ESP32S3
 /* EXT1 switches the pads from digital GPIO to RTC IO. Configure RTC pulls
  * explicitly before IDF latches them with HOLD and powers RTC_PERIPH down. */
 const gpio_num_t wake_pins[]={PTT_PIN,PTT2_PIN};
 for(unsigned i=0;i<sizeof(wake_pins)/sizeof(wake_pins[0]);i++) {
   ESP_ERROR_CHECK(rtc_gpio_init(wake_pins[i]));
   ESP_ERROR_CHECK(rtc_gpio_set_direction(wake_pins[i],RTC_GPIO_MODE_INPUT_ONLY));
   ESP_ERROR_CHECK(rtc_gpio_pulldown_dis(wake_pins[i]));
   ESP_ERROR_CHECK(rtc_gpio_pullup_en(wake_pins[i]));
 }
 ESP_ERROR_CHECK(esp_sleep_enable_ext1_wakeup_io(PTT_WAKE_MASK,ESP_EXT1_WAKEUP_ANY_LOW));
#else
 ESP_ERROR_CHECK(esp_deep_sleep_enable_gpio_wakeup(PTT_WAKE_MASK,ESP_GPIO_WAKEUP_GPIO_LOW));
#endif
 printf("SLEEP wake mask=%llx LOW\n",(unsigned long long)PTT_WAKE_MASK);fflush(stdout);
 usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(30));esp_deep_sleep_start();
}
static void console(void) {
 static char line[48];static unsigned pos;uint8_t ch;
 while(usb_serial_jtag_read_bytes(&ch,1,0)==1) {
   if(ch=='\n'||ch=='\r') {
     if(!pos)continue;
     line[pos]=0;pos=0;
     if(!strcmp(line,"stay")) {service_until=now_ms()+120000;printf("STAY 120s\n");}
     else if(!strcmp(line,"pair"))begin_pair();
     else if(!strcmp(line,"tone")) {awake_until=now_ms()+15000;test_until=now_ms()+5000;begin_stream(true);}
     else if(!strcmp(line,"mic")) {service_until=now_ms()+120000;test_until=now_ms()+10000;begin_stream(false);}
     else if(!strcmp(line,"drop")) {stop_mic();active=false;stopping=false;test_until=0;test_drop=true;printf("RADIO SILENT (timeout test)\n");}
     else if(!strcmp(line,"stop")) {test_until=0;begin_stop();}
     else if(!strcmp(line,"sleep")) {awake_until=service_until=0;test_until=0;begin_stop();}
     else if(!strcmp(line,"bootloader")) {REG_SET_BIT(RTC_CNTL_OPTION1_REG,RTC_CNTL_FORCE_DOWNLOAD_BOOT);esp_restart();}
     else if(!strcmp(line,"status"))printf("STATUS paired=%u pairing=%u active=%u stop=%u ack=%lu tx=%lu fail=%lu ptt=%d boot=%d\n",
       paired,pairing,active,stopping,(unsigned long)ack_seq,(unsigned long)tx_count,(unsigned long)tx_fail,!gpio_get_level(PTT_PIN),!gpio_get_level(BOOT_PIN));
     printf("BUTTONS raw=%u stable=%u winner=%u stream=%u\n",read_buttons(),buttons.stable,buttons.winner,stream_button);
     printf("RADIO rx=%lu drop=%lu size=%lu header=%lu peer=%lu auth=%lu last_type=%u last_flags=%u last_session=%lu last_seq=%lu session=%lu control=%lu\n",
       (unsigned long)radio_rx,(unsigned long)radio_drop,(unsigned long)radio_size,
       (unsigned long)radio_header,(unsigned long)radio_peer,(unsigned long)radio_auth,
       last_reply.type,last_reply.flags,(unsigned long)last_reply.session,(unsigned long)last_reply.sequence,
       (unsigned long)session,(unsigned long)control_seq);
     printf("TX_TIMING slow=%lu max_ms=%lu\n",(unsigned long)tx_slow,(unsigned long)tx_max_ms);
     fflush(stdout);
   } else if(pos<sizeof(line)-1)line[pos++]=ch;
 }
}
void app_main(void) {
 gpio_deep_sleep_hold_dis();gpio_hold_dis(MIC_SCK);gpio_hold_dis(MIC_WS);
#if LED_PIN >= 0
 gpio_hold_dis(LED_PIN);
#endif
#if CONFIG_IDF_TARGET_ESP32S3
 rtc_gpio_deinit(PTT_PIN);rtc_gpio_deinit(PTT2_PIN);
#endif
 gpio_config_t keys={.pin_bit_mask=PTT_WAKE_MASK|(1ULL<<BOOT_PIN),.mode=GPIO_MODE_INPUT,.pull_up_en=1};
 ESP_ERROR_CHECK(gpio_config(&keys));
#if LED_PIN >= 0
#if RGB_LED
 led_strip_config_t strip_cfg={.strip_gpio_num=LED_PIN,.max_leds=1,.led_model=LED_MODEL_WS2812,.led_pixel_format=LED_PIXEL_FORMAT_GRB};
 led_strip_rmt_config_t rmt={.clk_src=RMT_CLK_SRC_DEFAULT,.resolution_hz=10000000};
 ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_cfg,&rmt,&strip));
#else
 gpio_set_direction(LED_PIN,GPIO_MODE_OUTPUT);
#endif
#endif
 led(false);
 usb_serial_jtag_driver_config_t usb={.tx_buffer_size=2048,.rx_buffer_size=256};ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
 ESP_ERROR_CHECK(nvs_flash_init());ESP_ERROR_CHECK(nvs_open("funkptt_tx",NVS_READWRITE,&nvs));
 size_t size=sizeof(peer);paired=nvs_get_blob(nvs,"peer",&peer,&size)==ESP_OK && size==sizeof(peer)&&peer.version==1;
 ESP_ERROR_CHECK(esp_netif_init());ESP_ERROR_CHECK(esp_event_loop_create_default());
 wifi_init_config_t wifi=WIFI_INIT_CONFIG_DEFAULT();ESP_ERROR_CHECK(esp_wifi_init(&wifi));
 ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
 ESP_ERROR_CHECK(esp_wifi_start());ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
 ESP_ERROR_CHECK(esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE));ESP_ERROR_CHECK(esp_now_init());
 const uint8_t pmk[16]=FP_PMK;ESP_ERROR_CHECK(esp_now_set_pmk(pmk));
 rx=xQueueCreate(16,sizeof(message_t));sent=xSemaphoreCreateBinary();assert(rx&&sent);
 ESP_ERROR_CHECK(esp_now_register_recv_cb(on_rx));ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));
 add_peer(broadcast,false);if(paired)add_peer(peer.mac,true);
 i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
 channel.dma_desc_num=6;channel.dma_frame_num=80;
 ESP_ERROR_CHECK(i2s_new_channel(&channel,NULL,&mic));
 i2s_std_config_t audio={.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000),
   .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO),
   .gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=MIC_SCK,.ws=MIC_WS,.dout=I2S_GPIO_UNUSED,.din=MIC_SD}};
 ESP_ERROR_CHECK(i2s_channel_init_std_mode(mic,&audio));gpio_pulldown_en(MIC_SD);
 awake_until=now_ms()+((esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_GPIO || esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT1)?1500:15000);
 printf("READY %s PTT=%d/%d BOOT=%d LED=%d I2S=%d/%d/%d paired=%u wake=%d\n",BOARD_NAME,PTT_PIN,PTT2_PIN,BOOT_PIN,LED_PIN,MIC_SCK,MIC_WS,MIC_SD,paired,esp_sleep_get_wakeup_cause());fflush(stdout);
 printf("RESET reason=%d\n",esp_reset_reason());fflush(stdout);
 while(1) {
   console();receive();int64_t now=now_ms();
   uint8_t raw=read_buttons();
   ptt_buttons_tick(&buttons,raw,now);
   bool boot=!gpio_get_level(BOOT_PIN);
   if(!boot) {boot_since=0;boot_triggered=false;}
   else {if(!boot_since)boot_since=now;
     if(!boot_triggered && now-boot_since>=3000) {
       if(active)begin_stop();
       if(!stopping) {begin_pair();boot_triggered=true;}
     }
   }
   if(pairing) {

     if(pair_retry_at && now>=pair_retry_at) {
       esp_now_del_peer(peer.mac);offered=false;pair_retry_at=0;next_pair=0;
     }
     if(now>=pair_end) {
       pairing=false;if(paired)add_peer(peer.mac,true);
       error_until=now+1500;awake_until=now+1500;printf("PAIR timeout\n");
     }
     else if(now>=next_pair) {next_pair=now+300;send_packet(offered?FP_CONFIRM:FP_HELLO,false,NULL,0,offered,++seq);}
   } else {
     bool wanted=buttons.stable||now<test_until;
     if(wanted&&!active&&!stopping&&!boot&&!test_drop)begin_stream(now<test_until);
     if(active&&!wanted)begin_stop();
     if(active && now-heartbeat>=100) {
       heartbeat=now;control_seq=seq++;send_packet(FP_PTT,true,NULL,0,true,control_seq);
     }
     if(active)audio_tick();
     if(stopping) {
       if(stop_ack||now>=stop_deadline) {
         printf("PTT STOP ack=%u samples=%lu\n",stop_ack,(unsigned long)audio_index);
         stopping=false;awake_until=now+500;
       } else if(now-heartbeat>=30) {heartbeat=now;send_packet(FP_PTT,false,NULL,0,true,control_seq);}
     }
     #if PTT_COUNT == 2
     if(paired&&!active&&!stopping&&!wanted&&now>=next_probe) {
       next_probe=now+1000;probe_seq=++seq;send_packet(FP_PING,false,NULL,0,true,probe_seq);
     }
#endif
     if(!wanted)test_drop=false;
   }
   status_led(now);
   if(!active&&!stopping&&!pairing&&!raw&&!boot&&now>=awake_until&&now>=service_until)sleep_now();
   vTaskDelay(pdMS_TO_TICKS(1));
 }
}
