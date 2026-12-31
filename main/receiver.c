#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_now.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/soc.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "mbedtls/md.h"
#include "receiver.h"
#include "protocol.h"
#include "ptt_protocol.h"

#define RING_SIZE 4096
#define PREFILL 480 /* 30ms */
typedef struct { uint8_t mac[6]; int len; uint8_t data[250]; } rx_item_t;
typedef struct { uint32_t version; uint8_t mac[6],key[16]; } pairing_t;
static QueueHandle_t queue;
static pairing_t pair,candidate;
static bool paired,candidate_valid,held,draining,playing;
static uint32_t session,last_control_seq,next_sample,end_sample;
static int64_t pair_until,last_seen,drain_until,error_until,tone_until,key_until;
static int64_t bootloader_at;
static int16_t ring[RING_SIZE];
static unsigned head,tail,count;
static uint32_t packets,lost_samples,underruns,audio_frames;
static volatile uint32_t queue_drops;
/* TX attempts/API errors/last error, TX success/failure, audio seen/accepted,
 * last audio header (version | flags<<8 | samples<<16). No keys or PCM. */
static volatile uint32_t radio_diag[8];
static nvs_handle_t nvs;
/* version, enabled, modifiers, six Keyboard/Keypad usages */
static uint8_t shortcut[9]={1,1,0,PTT_KEYCODE,0,0,0,0,0};
static uint8_t config_result,config2_result;
static uint8_t shortcut2[9]={1,1,0,0x69,0,0,0,0,0}; /* F14 */
static uint8_t active_button=1,sender_buttons;
static bool valid_shortcut(const uint8_t *p) {
 if(p[0]!=1 || p[1]>1)return false;
 bool any=p[2]!=0;
 for(unsigned i=3;i<9;i++) {
   if(p[i] && (p[i]<4 || p[i]>0xA4))return false;
   if(p[i]) {any=true;for(unsigned j=3;j<i;j++)if(p[j]==p[i])return false;}
 }
 if(!p[1])return !any;
 return any;
}
void receiver_config_get(uint8_t *out) {
 memset(out,0,32);memcpy(out,shortcut,9);out[9]=config_result;
}
void receiver_config_set(const uint8_t *data,size_t len) {
 if(len!=32 || !valid_shortcut(data)) {config_result=1;return;}
 for(unsigned i=9;i<32;i++)if(data[i]) {config_result=1;return;}
 if(receiver_ptt()) {config_result=2;return;}
 if(nvs_set_blob(nvs,"shortcut",data,9)!=ESP_OK || nvs_commit(nvs)!=ESP_OK) {config_result=3;return;}
 memcpy(shortcut,data,9);config_result=0;
}
void receiver_config2_get(uint8_t *out) {
 memset(out,0,32);memcpy(out,shortcut2,9);out[9]=config2_result;
 out[10]=sender_buttons; /* 0 unknown since boot, 1 single, 2 dual */
 out[11]=receiver_ptt()?active_button:0;
}
void receiver_config2_set(const uint8_t *data,size_t len) {
 if(len!=32 || !valid_shortcut(data)) {config2_result=1;return;}
 for(unsigned i=9;i<32;i++)if(data[i]) {config2_result=1;return;}
 if(receiver_ptt()) {config2_result=2;return;}
 if(nvs_set_blob(nvs,"shortcut2",data,9)!=ESP_OK || nvs_commit(nvs)!=ESP_OK) {config2_result=3;return;}
 memcpy(shortcut2,data,9);config2_result=0;
}
void receiver_keyboard(uint8_t *modifier,uint8_t keys[6]) {
 *modifier=0;memset(keys,0,6);
 const uint8_t *c=active_button==2?shortcut2:shortcut;
 if(c[1] && receiver_ptt()) {*modifier=c[2];memcpy(keys,c+3,6);}
}
static void tag(const uint8_t *key,const void *data,size_t size,uint8_t *out) {
 uint8_t digest[32];
 mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),key,16,data,size,digest);
 memcpy(out,digest,16);
}
static bool authenticated(rx_item_t *item,const uint8_t *key) {
 if(item->len<(int)sizeof(fp_header_t)+16)return false;
 uint8_t expected[16];tag(key,item->data,item->len-16,expected);
 unsigned difference=0;for(unsigned i=0;i<16;i++)difference|=expected[i]^item->data[item->len-16+i];
 if(difference)return false;
 item->len-=16;
 return true;
}
static int64_t ms(void) { return esp_timer_get_time()/1000; }
static void clear_audio(void) { head=tail=count=0; playing=false; }
static void stop(void) { held=draining=false; clear_audio(); }
static bool add_peer(const pairing_t *p,bool encrypt) {
 esp_now_peer_info_t info={.channel=RADIO_CHANNEL,.ifidx=WIFI_IF_STA,.encrypt=encrypt};
 memcpy(info.peer_addr,p->mac,6); memcpy(info.lmk,p->key,16);
 return (esp_now_is_peer_exist(p->mac)?esp_now_mod_peer(&info):esp_now_add_peer(&info))==ESP_OK;
}
static void discard_candidate(void) {
 if(!candidate_valid)return;
 esp_now_del_peer(candidate.mac);candidate_valid=false;
 /* A re-pair candidate can temporarily replace the same stored MAC/key. */
 if(paired && !add_peer(&pair,true))error_until=ms()+2000;
}
static void reply(const uint8_t *mac,const fp_header_t *request,uint8_t type,const void *payload,size_t size) {
 uint8_t data[80]; fp_header_t h=*request; h.type=type;h.samples=0;
 memcpy(data,&h,sizeof(h)); if(size)memcpy(data+sizeof(h),payload,size);
 size_t len=sizeof(h)+size;
 if(type!=FP_OFFER && paired && !memcmp(mac,pair.mac,6)) {tag(pair.key,data,len,data+len);len+=16;}
 radio_diag[0]++;
 esp_err_t result=esp_now_send(mac,data,len);
 if(result!=ESP_OK) {radio_diag[1]++;radio_diag[2]=(uint32_t)result;}
}
static void sent(const uint8_t *mac,esp_now_send_status_t status) {
 (void)mac;radio_diag[status==ESP_NOW_SEND_SUCCESS?3:4]++;
}
static void received(const esp_now_recv_info_t *info,const uint8_t *data,int len) {
 if(len<(int)sizeof(fp_header_t)||len>250)return;
 rx_item_t item;memcpy(item.mac,info->src_addr,6);item.len=len;memcpy(item.data,data,len);
 if(xQueueSend(queue,&item,0)!=pdTRUE)queue_drops++;
}
void receiver_init(void) {
 ESP_ERROR_CHECK(nvs_flash_init());
 ESP_ERROR_CHECK(nvs_open("funkptt",NVS_READWRITE,&nvs));
 uint8_t saved[9];size_t saved_len=sizeof(saved);
 if(nvs_get_blob(nvs,"shortcut",saved,&saved_len)==ESP_OK && saved_len==9 && valid_shortcut(saved))memcpy(shortcut,saved,9);
 saved_len=sizeof(saved);
 if(nvs_get_blob(nvs,"shortcut2",saved,&saved_len)==ESP_OK && saved_len==9 && valid_shortcut(saved))memcpy(shortcut2,saved,9);
 size_t len=sizeof(pair);
 paired=nvs_get_blob(nvs,"peer",&pair,&len)==ESP_OK && len==sizeof(pair) && pair.version==1;
 ESP_ERROR_CHECK(esp_netif_init()); ESP_ERROR_CHECK(esp_event_loop_create_default());
 wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
 ESP_ERROR_CHECK(esp_wifi_init(&cfg)); ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
 ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA)); ESP_ERROR_CHECK(esp_wifi_start());
 ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
 ESP_ERROR_CHECK(esp_wifi_set_channel(RADIO_CHANNEL,WIFI_SECOND_CHAN_NONE));
 ESP_ERROR_CHECK(esp_now_init());
 const uint8_t pmk[16]=FP_PMK;ESP_ERROR_CHECK(esp_now_set_pmk(pmk));
 queue=xQueueCreate(32,sizeof(rx_item_t));assert(queue);
 if(paired)assert(add_peer(&pair,true));
 ESP_ERROR_CHECK(esp_now_register_recv_cb(received));
 ESP_ERROR_CHECK(esp_now_register_send_cb(sent));
}
void receiver_pair(void) { stop();key_until=0; pair_until=ms()+30000; }
bool receiver_paired(void) { return paired; }
bool receiver_pairing(void) { return pair_until>ms(); }
bool receiver_ptt(void) { return held || draining || key_until>ms(); }
bool receiver_error(void) { return error_until>ms(); }
void receiver_usb_reset(void) { stop();tone_until=key_until=0; }
static void push(int16_t sample) {
 if(count==RING_SIZE) {tail=(tail+1)%RING_SIZE;count--;lost_samples++;}
 ring[head]=sample;head=(head+1)%RING_SIZE;count++;
}
static void process(rx_item_t *item) {
 fp_header_t h;memcpy(&h,item->data,sizeof(h));
 if(h.magic!=FP_MAGIC||(h.version!=1&&h.version!=2)||h.reserved||h.reserved2)return;
 if(h.version!=1 && h.type!=FP_PTT && h.type!=FP_AUDIO && h.type!=FP_PING)return;
 bool known=paired && memcmp(item->mac,pair.mac,6)==0;
 /* A stored peer must also be able to confirm while the physical pairing
  * window is open; otherwise re-pairing two already paired boards deadlocks. */
 if(known && h.type==FP_CONFIRM && authenticated(item,pair.key) && item->len==sizeof(h)) {
   pair_until=0;
   discard_candidate();
   reply(item->mac,&h,FP_PAIRED,NULL,0);return;
 }
 if(h.type==FP_HELLO && receiver_pairing() && item->len==sizeof(h)) {
   /* After its retry timeout the sender removes the old peer and expects a
    * plaintext OFFER. An encrypted PAIRED reply cannot complete that retry. */
   if(candidate_valid && memcmp(item->mac,candidate.mac,6)!=0)return;
   if(!candidate_valid) {candidate.version=1;memcpy(candidate.mac,item->mac,6);
     esp_fill_random(candidate.key,16);candidate_valid=true;}
   if(!add_peer(&candidate,false))return;
   uint8_t offer[23];memcpy(offer,candidate.key,16);esp_read_mac(offer+16,ESP_MAC_WIFI_STA);offer[22]=RADIO_CHANNEL;
   reply(item->mac,&h,FP_OFFER,offer,sizeof(offer));
   /* esp_now_send copies the payload. Peer encryption applies to future frames. */
   add_peer(&candidate,true);return;
 }
 if(h.type==FP_CONFIRM && receiver_pairing() && candidate_valid &&
    memcmp(item->mac,candidate.mac,6)==0 && authenticated(item,candidate.key) && item->len==sizeof(h)) {
   if(nvs_set_blob(nvs,"peer",&candidate,sizeof(candidate))!=ESP_OK || nvs_commit(nvs)!=ESP_OK) {
     error_until=ms()+2000;return;
   }
   if(paired && memcmp(pair.mac,candidate.mac,6))esp_now_del_peer(pair.mac);
   pair=candidate;paired=true;candidate_valid=false;pair_until=0;stop();
   reply(item->mac,&h,FP_PAIRED,NULL,0);return;
 }
 if(!known || receiver_pairing() || !authenticated(item,pair.key))return;
 if(h.type==FP_AUDIO) {
   radio_diag[5]++;radio_diag[7]=h.version|((uint32_t)h.flags<<8)|((uint32_t)h.samples<<16);
 }
 if(h.type==FP_CONFIRM && item->len==sizeof(h)) {reply(item->mac,&h,FP_PAIRED,NULL,0);return;}
 if(h.type==FP_PING && h.version==2 && item->len==sizeof(h) && h.flags==4) {
   sender_buttons=2;reply(item->mac,&h,FP_ACK,NULL,0);return;
 }
 if(h.type==FP_PTT && item->len==sizeof(h) && fp_ptt_flags_valid(h.version,h.flags)) {
   reply(item->mac,&h,FP_ACK,NULL,0);
   if(h.session!=session) {
     if(!(h.flags&1))return;
     stop();session=h.session;last_control_seq=h.sequence-1;next_sample=0;active_button=fp_ptt_button(h.version,h.flags);
   }
   if((int32_t)(h.sequence-last_control_seq)<=0)return;
   sender_buttons=h.version==2?2:1;
   last_control_seq=h.sequence;last_seen=ms();packets++;
   if(h.flags&1) {if(!draining)held=true;}
   else if(held) {held=false;draining=true;end_sample=h.sample_index;drain_until=ms()+80;}
   return;
 }
 if(!fp_ptt_flags_valid(h.version,h.flags) || !(h.flags&1) || fp_ptt_button(h.version,h.flags)!=active_button)return;
 if(h.type!=FP_AUDIO || h.session!=session || (!held&&!draining) || h.samples!=80 ||
    item->len!=(int)(sizeof(h)+2*h.samples))return;
 if(draining && (int32_t)(h.sample_index-end_sample)>=0)return;
 int32_t gap=(int32_t)(h.sample_index-next_sample);
 if(gap<0)return; /* duplicate or late audio */
 if(gap>1600) {clear_audio();gap=0;}
 for(int32_t i=0;i<gap;i++)push(0);
 lost_samples+=gap;
 for(unsigned i=0;i<h.samples;i++) {
   int16_t sample;memcpy(&sample,item->data+sizeof(h)+2*i,2);push(sample);
 }
 next_sample=h.sample_index+h.samples;last_seen=ms();packets++;
 radio_diag[6]++;
}
void receiver_tick(void) {
 rx_item_t item;unsigned budget=8;
 while(budget-- && xQueueReceive(queue,&item,0)==pdTRUE)process(&item);
 int64_t now=ms();
 if(bootloader_at && now>=bootloader_at) {
   REG_SET_BIT(RTC_CNTL_OPTION1_REG,RTC_CNTL_FORCE_DOWNLOAD_BOOT);
   esp_restart();
 }
 if(pair_until && now>=pair_until) {
   pair_until=0;
   discard_candidate();
 }
 if(held && now-last_seen>400) {stop();error_until=now+1000;}
 if(draining && (now>=drain_until || (count==0 && next_sample>=end_sample)))stop();
}
void receiver_audio(int16_t *out,size_t n) {
 audio_frames++; memset(out,0,n*sizeof(*out));
 if(tone_until>ms()) {
   /* 1kHz, -18dBFS, exactly 16 samples/cycle at 16kHz. */
   static const int16_t sine[16]={0,1567,2896,3784,4096,3784,2896,1567,0,-1567,-2896,-3784,-4096,-3784,-2896,-1567};
   static unsigned phase;for(size_t i=0;i<n;i++)out[i]=sine[(phase++)%16];return;
 }
 if(!held&&!draining)return;
 if(!playing && (count>=PREFILL || (draining&&count)))playing=true;
 if(!playing)return;
 /* Coarse drift correction: drop/repeat one sample per USB frame only when
  * outside the target window. Refine with resampling after sender tests. */
 if(count>PREFILL+160) {tail=(tail+1)%RING_SIZE;count--;}
 for(size_t i=0;i<n;i++) {
   if(!count) {if(held)underruns++;playing=false;break;}
   out[i]=ring[tail];tail=(tail+1)%RING_SIZE;count--;
 }
 if(held && playing && count<PREFILL-160 && count>0) {
   tail=(tail+RING_SIZE-1)%RING_SIZE;count++;
 }
}
void receiver_test(unsigned command) {
 switch(command) {
   case 1:tone_until=ms()+5000;break;
   case 2:if(!receiver_ptt())active_button=1;key_until=ms()+1000;break;
   case 3:receiver_pair();break;
   case 4:tone_until=key_until=0;stop();break;
   case 5:stop();key_until=tone_until=0;bootloader_at=ms()+300;break;
 }
}
void receiver_status(uint8_t *out) {
 memset(out,0,32);out[0]=1;out[1]=paired;out[2]=receiver_pairing();out[3]=receiver_ptt();
 out[4]=RADIO_CHANNEL;out[5]=shortcut[1]?shortcut[3]:0;
 esp_read_mac(out+6,ESP_MAC_WIFI_STA);
 memcpy(out+12,&packets,4);memcpy(out+16,&lost_samples,4);memcpy(out+20,&underruns,4);
 memcpy(out+24,&audio_frames,4);uint32_t dropped=queue_drops;memcpy(out+28,&dropped,4);
}
void receiver_radio_status(uint8_t *out) {
 for(unsigned i=0;i<8;i++) {uint32_t value=radio_diag[i];memcpy(out+4*i,&value,4);}
}
