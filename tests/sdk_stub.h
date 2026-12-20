#ifndef FUNKPTT_TEST_SDK_STUB_H
#define FUNKPTT_TEST_SDK_STUB_H
/* Host-only transport/NVS shims. This does not test cryptographic primitives. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define WIFI_IF_STA 0
#define WIFI_STORAGE_RAM 0
#define WIFI_MODE_STA 0
#define WIFI_PS_NONE 0
#define WIFI_SECOND_CHAN_NONE 0
#define ESP_MAC_WIFI_STA 0
#define NVS_READWRITE 0
#define MBEDTLS_MD_SHA256 0
#define RTC_CNTL_OPTION1_REG 0
#define RTC_CNTL_FORCE_DOWNLOAD_BOOT 0
#define REG_SET_BIT(a,b) ((void)0)
typedef int esp_err_t;
typedef int nvs_handle_t;
typedef struct { int unused; } wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() {0}
typedef struct {uint8_t peer_addr[6],lmk[16];int channel,ifidx;bool encrypt;} esp_now_peer_info_t;
typedef struct {const uint8_t *src_addr;} esp_now_recv_info_t;
typedef enum {ESP_NOW_SEND_SUCCESS,ESP_NOW_SEND_FAIL} esp_now_send_status_t;
static int64_t test_time;
static uint8_t saved_first[9],saved_second[9];
static bool has_first,has_second,nvs_fail;
static int sent_replies;
static int test_send_error;
static int64_t esp_timer_get_time(void){return test_time*1000;}
static int nvs_flash_init(void){return 0;}
static int nvs_open(const char *n,int mode,nvs_handle_t *h){*h=1;return 0;}
static int nvs_get_blob(int h,const char *key,void *out,size_t *len){
 bool second=!strcmp(key,"shortcut2");
 if(strcmp(key,"shortcut") && !second)return 1;
 if(!(second?has_second:has_first) || *len<9)return 1;
 memcpy(out,second?saved_second:saved_first,9);*len=9;return 0;
}
static int nvs_set_blob(int h,const char *key,const void *data,size_t len){
 if(nvs_fail)return 1;
 if(!strcmp(key,"shortcut")){memcpy(saved_first,data,9);has_first=true;}
 if(!strcmp(key,"shortcut2")){memcpy(saved_second,data,9);has_second=true;}
 return 0;
}
static int nvs_commit(int h){return nvs_fail?1:0;}
typedef struct {size_t size;unsigned used;uint8_t data[32][512];} test_queue_t;
typedef test_queue_t *QueueHandle_t;
#define pdTRUE 1
static QueueHandle_t xQueueCreate(unsigned count,size_t size){QueueHandle_t q=calloc(1,sizeof(*q));q->size=size;return q;}
static int xQueueSend(QueueHandle_t q,const void *p,int ticks){if(q->used==32)return 0;memcpy(q->data[q->used++],p,q->size);return 1;}
static int xQueueReceive(QueueHandle_t q,void *p,int ticks){if(!q->used)return 0;memcpy(p,q->data[0],q->size);memmove(q->data,q->data+1,--q->used*512);return 1;}
static int esp_netif_init(void){return 0;}
static int esp_event_loop_create_default(void){return 0;}
static int esp_wifi_init(wifi_init_config_t *c){return 0;}
static int esp_wifi_set_storage(int a){return 0;}
static int esp_wifi_set_mode(int a){return 0;}
static int esp_wifi_start(void){return 0;}
static int esp_wifi_set_ps(int a){return 0;}
static int esp_wifi_set_channel(int a,int b){return 0;}
static int esp_now_init(void){return 0;}
static int esp_now_set_pmk(const void *p){return 0;}
static int esp_now_register_recv_cb(void (*f)(const esp_now_recv_info_t *,const uint8_t *,int)){return 0;}
static int esp_now_register_send_cb(void (*f)(const uint8_t *,esp_now_send_status_t)){return 0;}
static bool esp_now_is_peer_exist(const void *p){return true;}
static int esp_now_mod_peer(const esp_now_peer_info_t *p){return 0;}
static int esp_now_add_peer(const esp_now_peer_info_t *p){return 0;}
static int esp_now_del_peer(const void *p){return 0;}
static int esp_now_send(const void *m,const void *p,size_t n){sent_replies++;return test_send_error;}
static void esp_read_mac(void *p,int t){memset(p,1,6);}
static void esp_fill_random(void *p,size_t n){memset(p,2,n);}
static void esp_restart(void){}
static const void *mbedtls_md_info_from_type(int t){return NULL;}
static int mbedtls_md_hmac(const void *a,const void *k,size_t kl,const void *d,size_t n,void *out){memset(out,0,32);return 0;}
#endif
