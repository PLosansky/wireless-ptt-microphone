idf_component_register(SRCS
  src/tusb.c src/common/tusb_fifo.c src/device/usbd.c src/device/usbd_control.c
  src/class/audio/audio_device.c src/class/hid/hid_device.c
  src/portable/synopsys/dwc2/dcd_dwc2.c src/portable/synopsys/dwc2/dwc2_common.c
  INCLUDE_DIRS src "../../main" REQUIRES freertos esp_hw_support esp_system esp_mm)
target_compile_definitions(${COMPONENT_LIB} PUBLIC CFG_TUSB_MCU=OPT_MCU_ESP32S3)
