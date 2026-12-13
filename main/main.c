#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_private/usb_phy.h"
#include "esp_timer.h"
#include "led_strip.h"
#include "tusb.h"
#include "receiver.h"
uint32_t usb_diagnostics[8];

void app_main(void) {
 gpio_config_t button={.pin_bit_mask=1ULL<<BOOT_GPIO,.mode=GPIO_MODE_INPUT,.pull_up_en=1};
 ESP_ERROR_CHECK(gpio_config(&button));
 led_strip_handle_t led;
 led_strip_config_t strip={.strip_gpio_num=LED_GPIO,.max_leds=1,.led_model=LED_MODEL_WS2812,
   .led_pixel_format=LED_PIXEL_FORMAT_GRB};
 led_strip_rmt_config_t rmt={.clk_src=RMT_CLK_SRC_DEFAULT,.resolution_hz=10000000};
 ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip,&rmt,&led));
 receiver_init();
 usb_phy_handle_t phy;
 usb_phy_config_t conf={.controller=USB_PHY_CTRL_OTG,.target=USB_PHY_TARGET_INT,
   .otg_mode=USB_OTG_MODE_DEVICE,.otg_speed=USB_PHY_SPEED_FULL};
 ESP_ERROR_CHECK(usb_new_phy(&conf,&phy));
 tusb_rhport_init_t init={.role=TUSB_ROLE_DEVICE,.speed=TUSB_SPEED_FULL};
 assert(tusb_init(0,&init));
 int64_t pressed=0,last_led=0; bool triggered=false,armed=false;
 bool reported=false,was_mounted=false;
 uint8_t previous[7]={0};
 while(1) {
   tud_task_ext(1,false);
   receiver_tick();
   int64_t now=esp_timer_get_time()/1000;
   bool down=!gpio_get_level(BOOT_GPIO);
   /* A button held across reset must first be released. */
   if(!down) { armed=true; pressed=0; triggered=false; }
   else if(armed) {
     if(!pressed)pressed=now;
     if(!triggered && now-pressed>=3000) { receiver_pair(); triggered=true; }
   }
   bool mounted=tud_mounted();
   if(!mounted) { reported=false; was_mounted=false; }
   bool desired=receiver_ptt();
   uint8_t keyboard[7];receiver_keyboard(keyboard,keyboard+1);
   bool changed=memcmp(previous,keyboard,7)!=0;
   usb_diagnostics[0]++;
   usb_diagnostics[1]=(uint32_t)now;
   usb_diagnostics[2]=(mounted?1:0)|(tud_suspended()?2:0)|(tud_hid_ready()?4:0)|(reported?8:0)|(desired?16:0);
   if(tud_suspended() && changed)tud_remote_wakeup();
   if(tud_hid_ready() && (changed || !was_mounted)) {
     if(tud_hid_keyboard_report(1,keyboard[0],keyboard+1)) {
       memcpy(previous,keyboard,7);reported=desired;was_mounted=true;usb_diagnostics[3]++;
     }
   }
   if(now-last_led>=40) {
     last_led=now; unsigned r=0,g=0,b=0;
     if(receiver_pairing())b=((now/250)%2)?24:0;
     else if(receiver_error())r=24;
     else if(desired)g=24;
     else if(receiver_paired())b=3;
     else {r=12;g=8;}
     led_strip_set_pixel(led,0,r,g,b); led_strip_refresh(led);
   }
 }
}
