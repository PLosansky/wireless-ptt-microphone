#pragma once
#include "sdkconfig.h"

/* Board defaults; override individual pins/brightness with -D at build time. */
#if CONFIG_IDF_TARGET_ESP32S3
#define BOARD_NAME "ESP32-S3 dual PTT"
#ifndef PTT_PIN
#define PTT_PIN 4
#endif
#ifndef PTT2_PIN
#define PTT2_PIN 5
#endif
#ifndef BOOT_PIN
#define BOOT_PIN 0
#endif
#ifndef MIC_SCK
#define MIC_SCK 7
#endif
#ifndef MIC_WS
#define MIC_WS 8
#endif
#ifndef MIC_SD
#define MIC_SD 9
#endif
#ifndef LED_PIN
#define LED_PIN 48 /* -1 disables the LED entirely */
#endif
#define RGB_LED 1
#define PTT_COUNT 2
#else
#define BOARD_NAME "Beetle ESP32-C3 V2"
#ifndef PTT_PIN
#define PTT_PIN 0
#endif
#ifndef PTT2_PIN
#define PTT2_PIN -1
#endif
#ifndef BOOT_PIN
#define BOOT_PIN 9
#endif
#ifndef MIC_SCK
#define MIC_SCK 4
#endif
#ifndef MIC_WS
#define MIC_WS 6
#endif
#ifndef MIC_SD
#define MIC_SD 5
#endif
#ifndef LED_PIN
#define LED_PIN 10
#endif
#define RGB_LED 0
#define PTT_COUNT 1
#endif
#ifndef LED_BRIGHTNESS
#define LED_BRIGHTNESS 24 /* 0..24, maximum channel value, out of 255 */
#endif
_Static_assert(LED_BRIGHTNESS>=0 && LED_BRIGHTNESS<=24,"LED brightness must be 0..24");
#define PTT_MASK (1ULL<<PTT_PIN)
#if PTT_COUNT == 2
#define PTT_WAKE_MASK (PTT_MASK | (1ULL<<PTT2_PIN))
_Static_assert(PTT_PIN<=21 && PTT2_PIN<=21,"S3 wake pins must be RTC GPIOs");
#else
#define PTT_WAKE_MASK PTT_MASK
#endif
