#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define BOOT_GPIO 0
#ifndef FP_RECEIVER_LED_GPIO
#define FP_RECEIVER_LED_GPIO 21
#endif
#define LED_GPIO FP_RECEIVER_LED_GPIO
#define RADIO_CHANNEL 6
#define PTT_KEYCODE 0x42 /* USB HID F9 */
void receiver_init(void);
void receiver_tick(void);
void receiver_pair(void);
bool receiver_paired(void);
bool receiver_pairing(void);
bool receiver_ptt(void);
bool receiver_error(void);
void receiver_audio(int16_t *out, size_t samples);
void receiver_status(uint8_t *out);
void receiver_radio_status(uint8_t *out);
void receiver_test(unsigned command);
void receiver_usb_reset(void);
void receiver_config_get(uint8_t *out);
void receiver_config_set(const uint8_t *data, size_t len);
void receiver_config2_get(uint8_t *out);
void receiver_config2_set(const uint8_t *data, size_t len);
void receiver_keyboard(uint8_t *modifier, uint8_t keys[6]);
extern uint32_t usb_diagnostics[8];
