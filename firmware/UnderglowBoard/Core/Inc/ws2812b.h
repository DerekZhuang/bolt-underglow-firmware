/**
 * ws2812b.h
 * WS2812B driver for the BOLT underglow board (STM32C092RCT6).
 *
 * How it works
 *   TIM2 runs from the 48 MHz HSI48 with ARR = 59, so one PWM period is
 *   60 ticks = 1.25 us = one WS2812B bit (800 kHz). For each bit, DMA writes
 *   a compare value into CCRx: a short high pulse for 0, a long one for 1.
 *   No CPU bit-banging.
 *
 * Timing (verify against the datasheet of the strip you actually buy)
 *   T0H = 16 ticks = 333 ns   (WS2812B original: 250 to 550 ns, V5: 220 to 380 ns)
 *   T1H = 38 ticks = 792 ns   (WS2812B original: 650 to 950 ns, V5: 580 to 1000 ns)
 *   Reset = line low for at least 1 ms (V5 needs > 280 us, original > 50 us)
 *
 * After a frame the channel is left running with CCR = 0, so the data line is
 * actively driven low between frames (no floating input, no back-feeding).
 *
 * CubeMX settings this relies on (already in UnderglowBoard.ioc)
 *   TIM2: Prescaler 0, Period 59, PWM mode 1, polarity high, output preload on
 *   DMA: one channel per TIM2_CHx, Memory to Peripheral, Normal mode,
 *        memory increment on, Word / Word alignment
 *   NVIC: DMA interrupts enabled
 */
#ifndef WS2812B_H
#define WS2812B_H

#include "stm32c0xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

#define WS2812B_TICKS_T0H      16u
#define WS2812B_TICKS_T1H      38u
#define WS2812B_BITS_PER_LED   24u
#define WS2812B_TAIL_SLOTS     2u   /* trailing 0% duty slots so CCR ends at 0 */
#define WS2812B_RESET_MS       2u   /* HAL tick difference of 2 guarantees >= 1 ms low */
#define WS2812B_MAX_STRIPS     4u   /* TIM2 CH1 to CH4 */

/* Estimated current for one color channel at full brightness (255).
 * 20 mA x 3 channels = 60 mA per LED at full white, matching the design notes
 * budget. Replace with a measured value once you have the real strip. */
#define WS2812B_MA_PER_CHANNEL 20u

/* DMA buffer length in 32-bit words for a strip of n LEDs. */
#define WS2812B_DMA_LEN(n)     ((uint32_t)(n) * WS2812B_BITS_PER_LED + WS2812B_TAIL_SLOTS)

typedef struct
{
  uint8_t r;
  uint8_t g;
  uint8_t b;
} ws2812b_rgb_t;

typedef struct
{
  TIM_HandleTypeDef *htim;
  uint32_t channel;            /* TIM_CHANNEL_1 to TIM_CHANNEL_4 */
  ws2812b_rgb_t *pixels;       /* num_leds entries, written by the app */
  uint32_t *dma_buf;           /* WS2812B_DMA_LEN(num_leds) words, owned by the driver */
  uint16_t num_leds;
  uint8_t brightness;          /* 0 to 255, applied when the frame is encoded */
  uint16_t current_limit_ma;   /* 0 = no limit */
  uint16_t last_estimate_ma;   /* estimated draw of the last frame sent, after limiting */
  volatile bool busy;          /* DMA transfer in progress */
  volatile uint32_t done_tick; /* HAL tick when the last transfer finished */
} ws2812b_strip_t;

/* Register a strip and drive its data line low with an all-off frame.
 * pixels must hold num_leds entries, dma_buf WS2812B_DMA_LEN(num_leds) words. */
HAL_StatusTypeDef ws2812b_init(ws2812b_strip_t *strip, TIM_HandleTypeDef *htim,
                               uint32_t channel, ws2812b_rgb_t *pixels,
                               uint32_t *dma_buf, uint16_t num_leds);

void ws2812b_set_pixel(ws2812b_strip_t *strip, uint16_t index, uint8_t r, uint8_t g, uint8_t b);
void ws2812b_fill(ws2812b_strip_t *strip, uint8_t r, uint8_t g, uint8_t b);
void ws2812b_clear(ws2812b_strip_t *strip);
void ws2812b_set_brightness(ws2812b_strip_t *strip, uint8_t brightness);
void ws2812b_set_current_limit(ws2812b_strip_t *strip, uint16_t limit_ma);

/* True when the previous frame has finished and the reset time has passed. */
bool ws2812b_is_ready(const ws2812b_strip_t *strip);

/* Encode pixels and start the DMA transfer. Non-blocking.
 * Returns HAL_BUSY if the previous frame or its reset time is not finished. */
HAL_StatusTypeDef ws2812b_show(ws2812b_strip_t *strip);

/* Call from HAL_TIM_PWM_PulseFinishedCallback(). */
void ws2812b_on_pulse_finished(TIM_HandleTypeDef *htim);

/* Encoder used by ws2812b_show(), exposed for host-side unit tests.
 * Returns the estimated current in mA after brightness and current limiting. */
uint16_t ws2812b_encode(const ws2812b_rgb_t *pixels, uint16_t num_leds,
                        uint8_t brightness, uint16_t current_limit_ma,
                        uint32_t *dma_buf);

#endif /* WS2812B_H */
