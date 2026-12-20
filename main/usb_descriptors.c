#include <string.h>
#include <stdio.h>
#include "esp_mac.h"
#include "tusb.h"

/* TinyUSB example VID/PID: local prototype only, not an allocated product ID. */
static const tusb_desc_device_t device = {
 .bLength=sizeof(tusb_desc_device_t), .bDescriptorType=TUSB_DESC_DEVICE,
 .bcdUSB=0x0200, .bDeviceClass=TUSB_CLASS_MISC, .bDeviceSubClass=2,
 .bDeviceProtocol=1, .bMaxPacketSize0=64, .idVendor=0xCAFE, .idProduct=0x4019,
 .bcdDevice=0x0100, .iManufacturer=1, .iProduct=2, .iSerialNumber=3, .bNumConfigurations=1
};
uint8_t const *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
static const uint8_t hid_report[] = {
 TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(1)),
 /* Separate vendor collection, 32-byte feature report for diagnostics. */
 0x06,0x00,0xff, 0x09,0x01, 0xa1,0x01, 0x85,0x02,
 0x09,0x01, 0x15,0x00, 0x26,0xff,0x00, 0x75,0x08, 0x95,0x20, 0xb1,0x02,
 0x85,0x03, 0x09,0x02, 0x75,0x08, 0x95,0x20, 0xb1,0x02,
 0x85,0x04, 0x09,0x03, 0x75,0x08, 0x95,0x20, 0xb1,0x02,
 0x85,0x05, 0x09,0x04, 0x75,0x08, 0x95,0x20, 0xb1,0x02,
 0x85,0x06, 0x09,0x05, 0x75,0x08, 0x95,0x20, 0xb1,0x02, 0xc0
};
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) { (void)instance; return hid_report; }
#define TOTAL_LEN (TUD_CONFIG_DESC_LEN + CFG_TUD_AUDIO_FUNC_1_DESC_LEN + TUD_HID_DESC_LEN)
static const uint8_t configuration[] = {
 TUD_CONFIG_DESCRIPTOR(1,3,0,TOTAL_LEN,TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP,250),
 TUD_AUDIO_DESC_IAD(0,2,0),
 TUD_AUDIO_DESC_STD_AC(0,0,4),
 TUD_AUDIO_DESC_CS_AC(0x0200,AUDIO_FUNC_MICROPHONE,
   TUD_AUDIO_DESC_CLK_SRC_LEN+TUD_AUDIO_DESC_INPUT_TERM_LEN+TUD_AUDIO_DESC_OUTPUT_TERM_LEN,0),
 TUD_AUDIO_DESC_CLK_SRC(4,AUDIO_CLOCK_SOURCE_ATT_INT_FIX_CLK,AUDIO_CTRL_R,1,0),
 TUD_AUDIO_DESC_INPUT_TERM(1,AUDIO_TERM_TYPE_IN_GENERIC_MIC,3,4,1,0,0,0,0),
 TUD_AUDIO_DESC_OUTPUT_TERM(3,AUDIO_TERM_TYPE_USB_STREAMING,1,1,4,0,0),
 TUD_AUDIO_DESC_STD_AS_INT(1,0,0,0),
 TUD_AUDIO_DESC_STD_AS_INT(1,1,1,0),
 TUD_AUDIO_DESC_CS_AS_INT(3,0,AUDIO_FORMAT_TYPE_I,AUDIO_DATA_FORMAT_TYPE_I_PCM,1,0,0),
 TUD_AUDIO_DESC_TYPE_I_FORMAT(2,16),
 /* Synchronous source: USB consumes exactly 16 samples per millisecond. */
 TUD_AUDIO_DESC_STD_AS_ISO_EP(0x81,TUSB_XFER_ISOCHRONOUS|TUSB_ISO_EP_ATT_SYNCHRONOUS,34,1),
 TUD_AUDIO_DESC_CS_AS_ISO_EP(0,0,0,0),
 TUD_HID_DESCRIPTOR(2,5,HID_ITF_PROTOCOL_NONE,sizeof(hid_report),0x82,16,1)
};
_Static_assert(sizeof(configuration)==TOTAL_LEN,"USB descriptor length mismatch");
uint8_t const *tud_descriptor_configuration_cb(uint8_t index) { (void)index; return configuration; }
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
 (void)langid;
 static uint16_t result[64];
 static char serial[13];
 const char *strings[]={"","FunkPTT","FunkPTT Mikrofon",serial,"FunkPTT Audio","FunkPTT F9"};
 if(index==0) { result[0]=0x0304; result[1]=0x0409; return result; }
 if(index>=sizeof(strings)/sizeof(strings[0])) return NULL;
 if(index==3 && !serial[0]) { uint8_t mac[6]; esp_read_mac(mac,ESP_MAC_WIFI_STA);
   snprintf(serial,sizeof(serial),"%02X%02X%02X%02X%02X%02X",mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]); }
 size_t n=strlen(strings[index]); if(n>63)n=63;
 for(size_t i=0;i<n;i++)result[i+1]=(uint8_t)strings[index][i];
 result[0]=(TUSB_DESC_STRING<<8)|(2*n+2); return result;
}
