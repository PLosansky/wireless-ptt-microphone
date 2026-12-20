#include <string.h>
#include "tusb.h"
#include "receiver.h"

bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const *r) {
 if(TU_U16_HIGH(r->wIndex)!=4 || TU_U16_LOW(r->wValue)!=0) return false;
 uint8_t selector=TU_U16_HIGH(r->wValue);
 if(selector==AUDIO_CS_CTRL_SAM_FREQ) {
   if(r->bRequest==AUDIO_CS_REQ_CUR) {
     uint32_t frequency=16000;
     return tud_audio_buffer_and_schedule_control_xfer(port,r,&frequency,sizeof(frequency));
   }
   if(r->bRequest==AUDIO_CS_REQ_RANGE) {
     audio_control_range_4_n_t(1) range={.wNumSubRanges=1,.subrange={{16000,16000,0}}};
     return tud_audio_buffer_and_schedule_control_xfer(port,r,&range,sizeof(range));
   }
 }
 if(selector==AUDIO_CS_CTRL_CLK_VALID && r->bRequest==AUDIO_CS_REQ_CUR) {
   uint8_t valid=1; return tud_audio_buffer_and_schedule_control_xfer(port,r,&valid,1);
 }
 return false;
}
bool tud_audio_tx_done_pre_load_cb(uint8_t port,uint8_t itf,uint8_t ep,uint8_t alt) {
 (void)port;(void)itf;(void)ep;(void)alt;
 int16_t pcm[16]; receiver_audio(pcm,16); tud_audio_write(pcm,sizeof(pcm)); return true;
}
bool tud_audio_set_itf_cb(uint8_t port,tusb_control_request_t const *r) { (void)port;(void)r; return true; }
bool tud_audio_set_itf_close_EP_cb(uint8_t port,tusb_control_request_t const *r) { (void)port;(void)r; return true; }
uint16_t tud_hid_get_report_cb(uint8_t instance,uint8_t id,hid_report_type_t type,uint8_t *buf,uint16_t len) {
 (void)instance;
 if(id==6 && type==HID_REPORT_TYPE_FEATURE) {
   uint8_t radio[32];receiver_radio_status(radio);
   if(len>32)len=32;
   memcpy(buf,radio,len);return len;
 }
 if((id==4 || id==5) && type==HID_REPORT_TYPE_FEATURE) {
   uint8_t config[32];if(id==5)receiver_config2_get(config);else receiver_config_get(config);
   if(len>32)len=32;
   memcpy(buf,config,len);return len;
 }
 if(id==3 && type==HID_REPORT_TYPE_FEATURE) {
   if(len>32)len=32;
   memcpy(buf,usb_diagnostics,len);return len;
 }
 if(id==2 && type==HID_REPORT_TYPE_FEATURE) {
   uint8_t status[32]={0}; receiver_status(status);
   if(len>sizeof(status))len=sizeof(status);
   memcpy(buf,status,len); return len;
 }
 return 0;
}
void tud_hid_set_report_cb(uint8_t instance,uint8_t id,hid_report_type_t type,uint8_t const *buf,uint16_t len) {
 (void)instance;
 if(id==2 && type==HID_REPORT_TYPE_FEATURE && len>=2 && buf[0]==0xA5) receiver_test(buf[1]);
 if(id==4 && type==HID_REPORT_TYPE_FEATURE)receiver_config_set(buf,len);
 if(id==5 && type==HID_REPORT_TYPE_FEATURE)receiver_config2_set(buf,len);
}
void tud_umount_cb(void) { usb_diagnostics[4]++;receiver_usb_reset(); }
void tud_suspend_cb(bool wake) { usb_diagnostics[5]++;usb_diagnostics[7]=wake; }
void tud_hid_report_complete_cb(uint8_t instance,uint8_t const *report,uint16_t len) {
 (void)instance;(void)report;(void)len;usb_diagnostics[6]++;
}
