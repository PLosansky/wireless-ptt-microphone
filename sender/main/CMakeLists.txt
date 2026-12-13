idf_component_register(SRCS sender.c INCLUDE_DIRS "." "../../main"
 REQUIRES esp_wifi esp_event nvs_flash esp_timer esp_driver_gpio esp_driver_i2s esp_driver_usb_serial_jtag mbedtls)
