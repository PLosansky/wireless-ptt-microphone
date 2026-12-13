idf_component_register(SRCS main.c usb_descriptors.c usb_audio.c receiver.c
  INCLUDE_DIRS "." REQUIRES tinyusb usb esp_wifi esp_event nvs_flash esp_timer driver led_strip mbedtls
  WHOLE_ARCHIVE)
