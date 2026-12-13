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

#define PTT_PIN 0 /* Actual wiring confirmed by the user's board photo. */
#define BOOT_PIN 9
#define LED_PIN 10
#define MIC_SCK 4
#define MIC_WS 6
#define MIC_SD 5
#define CHANNEL 6
typedef struct { uint32_t version; uint8_t mac[6],key[16]; } peer_t;
typedef struct { uint8_t mac[6],data[250]; int len; } message_t;
static peer_t peer;
static nvs_handle_t nvs;
static QueueHandle_t rx;
static SemaphoreHandle_t sent;
static volatile bool tx_ok;
static bool paired,pairing,offered,active,start_ack,stop_ack,stopping,tone,test_drop;
static bool i2s_on,boot_triggered,ptt_raw,ptt_stable;
static i2s_chan_handle_t mic;
static uint32_t session,seq,audio_index,control_seq,ack_seq,tx_count,tx_fail;
static int64_t pair_end,next_pair,heartbeat,stop_deadline,awake_until,test_until;
static int64_t boot_since,debounce_since,warm_until,last_ack,next_tone;
static int64_t service_until;
static int64_t pair_retry_at;
static uint32_t mic_frames,mic_nonzero[2],mic_peak[2],mic_errors;
static int64_t mic_report_at;
RTC_DATA_ATTR static bool mic_warmed;
static const uint8_t broadcast[6]={255,255,255,255,255,255};
static int64_t now_ms(void) {return esp_timer_get_time()/1000;}
static void led(bool on) {gpio_set_level(LED_PIN,on?1:0);}
static void hmac(const void *buf,size_t len,uint8_t *out) {
 uint8_t digest[32];mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),peer.key,16,buf,len,digest);memcpy(out,digest,16);
}
static bool valid(message_t *m) {
 if(m->len<40 || memcmp(m->mac,peer.mac,6))return false;
 uint8_t expected[16];hmac(m->data,m->len-16,expected);unsigned diff=0;
 for(unsigned i=0;i<16;i++)diff|=expected[i]^m->data[m->len-16+i];
 return diff==0;
}
static void on_rx(const esp_now_recv_info_t *info,const uint8_t *data,int len) {
 if(len<24||len>250)return;
 message_t m={.len=len};memcpy(m.mac,info->src_addr,6);memcpy(m.data,data,len);xQueueSend(rx,&m,0);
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
 uint8_t data[250];fp_header_t h={.magic=FP_MAGIC,.version=1,.type=type,.flags=held,
  .session=session,.sequence=sequence,.sample_index=audio_index,.samples=samples};
 memcpy(data,&h,24);size_t len=24+samples*2;
 if(samples)memcpy(data+24,payload,samples*2);
 if(auth) {hmac(data,len,data+len);len+=16;}
 xSemaphoreTake(sent,0);
 esp_err_t e=esp_now_send(auth?peer.mac:broadcast,data,len);
 if(e!=ESP_OK) {tx_fail++;return false;}
 /* One outstanding send; never let a late callback be attributed to a new packet. */
 if(xSemaphoreTake(sent,pdMS_TO_TICKS(100))!=pdTRUE) {
   printf("TX callback timeout; rebooting\n");fflush(stdout);esp_restart();
 }
 tx_count++;if(!tx_ok)tx_fail++;return tx_ok;
}
static void stop_mic(void) {
 if(i2s_on) {i2s_channel_disable(mic);i2s_on=false;}
}
static void begin_pair(void) {
 if(active||stopping)return;
 pairing=true;offered=paired;pair_end=now_ms()+30000;next_pair=0;
 pair_retry_at=paired?now_ms()+1200:0;
 session=esp_random();seq=0;audio_index=0;printf("PAIRING 30s\n");
}
static void receive(void) {
 message_t m;
 while(xQueueReceive(rx,&m,0)==pdTRUE) {
   fp_header_t h;memcpy(&h,m.data,24);
   if(h.magic!=FP_MAGIC||h.version!=1||h.session!=session)continue;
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
     paired=true;pairing=false;offered=false;awake_until=now_ms()+15000;
     printf("PAIRED %02x:%02x:%02x:%02x:%02x:%02x\n",peer.mac[0],peer.mac[1],peer.mac[2],peer.mac[3],peer.mac[4],peer.mac[5]);
   }
   if(h.type==FP_ACK && h.sequence==control_seq && !!h.flags==!stopping) {
     ack_seq=h.sequence;last_ack=now_ms();
     if(stopping)stop_ack=true;else start_ack=true;
   }
 }
}
static void begin_stream(bool use_tone) {
 if(!paired||pairing||active||stopping)return;
 session=esp_random();if(!session)session=1;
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
 gpio_hold_en(MIC_SCK);gpio_hold_en(MIC_WS);gpio_hold_en(LED_PIN);gpio_deep_sleep_hold_en();
 ESP_ERROR_CHECK(esp_deep_sleep_enable_gpio_wakeup(1ULL<<PTT_PIN,ESP_GPIO_WAKEUP_GPIO_LOW));
 printf("SLEEP wake=GPIO0 LOW\n");fflush(stdout);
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
     fflush(stdout);
   } else if(pos<sizeof(line)-1)line[pos++]=ch;
 }
}
void app_main(void) {
 gpio_deep_sleep_hold_dis();gpio_hold_dis(MIC_SCK);gpio_hold_dis(MIC_WS);gpio_hold_dis(LED_PIN);
 gpio_config_t keys={.pin_bit_mask=(1ULL<<PTT_PIN)|(1ULL<<BOOT_PIN),.mode=GPIO_MODE_INPUT,.pull_up_en=1};
 ESP_ERROR_CHECK(gpio_config(&keys));gpio_set_direction(LED_PIN,GPIO_MODE_OUTPUT);led(false);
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
 awake_until=now_ms()+(esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_GPIO?1500:15000);
 printf("READY Beetle V2 PTT=0 BOOT=9 LED=10 I2S=4/6/5 paired=%u wake=%d\n",paired,esp_sleep_get_wakeup_cause());fflush(stdout);
 while(1) {
   console();receive();int64_t now=now_ms();
   bool raw=!gpio_get_level(PTT_PIN);
   if(raw!=ptt_raw) {ptt_raw=raw;debounce_since=now;}
   if(now-debounce_since>=15)ptt_stable=raw;
   bool boot=!gpio_get_level(BOOT_PIN);
   if(!boot) {boot_since=0;boot_triggered=false;}
   else {if(!boot_since)boot_since=now;
     if(!boot_triggered && now-boot_since>=3000) {
       if(active)begin_stop();
       if(!stopping) {begin_pair();boot_triggered=true;}
     }
   }
   if(pairing) {
     led((now/200)%2);
     if(pair_retry_at && now>=pair_retry_at) {
       esp_now_del_peer(peer.mac);offered=false;pair_retry_at=0;next_pair=0;
     }
     if(now>=pair_end) {pairing=false;awake_until=now+1500;printf("PAIR timeout\n");}
     else if(now>=next_pair) {next_pair=now+300;send_packet(offered?FP_CONFIRM:FP_HELLO,false,NULL,0,offered,++seq);}
   } else {
     bool wanted=ptt_stable||now<test_until;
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
     led(active&&start_ack&&now-last_ack<400&&(tone||now>=warm_until));
     if(!wanted)test_drop=false;
   }
   if(!active&&!stopping&&!pairing&&!raw&&!boot&&now>=awake_until&&now>=service_until)sleep_now();
   vTaskDelay(pdMS_TO_TICKS(1));
 }
}
