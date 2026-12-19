// ws2812b driver, tim2 pwm + dma
// tim2 at 48mhz, arr 59 -> 60 ticks = 1.25us = 1 bit (800khz)
// dma writes ccr every bit, short pulse = 0, long pulse = 1
//
// timing (check against whatever strip we end up buying)
//   t0h 16 ticks = 333ns  (v5 wants 220-380ns, older ws2812b 250-550ns)
//   t1h 38 ticks = 792ns
//   reset = keep line low >= 1ms (v5 needs >280us)
//
// after a frame the channel keeps running w/ ccr=0 so the data line stays low
//
// cubemx stuff this needs (already in the .ioc):
//   tim2 psc 0, period 59, pwm1, polarity high, preload on
//   dma per channel mem->periph, normal mode, minc, word/word
//   dma irqs on
#ifndef WS2812B_H
#define WS2812B_H

#include "stm32c0xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

#define WS2812B_TICKS_T0H      16u
#define WS2812B_TICKS_T1H      38u
#define WS2812B_BITS_PER_LED   24u
#define WS2812B_TAIL_SLOTS     2u   // trailing 0s so ccr ends at 0
#define WS2812B_RESET_MS       2u   // tick diff of 2 = at least 1ms
#define WS2812B_MAX_STRIPS     4u   // tim2 ch1-4

// rough current per color channel at 255, 20ma x3 = 60ma/led full white
// TODO measure the real strip
#define WS2812B_MA_PER_CHANNEL 20u

// dma buffer size in words for n leds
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
  uint32_t channel;            // TIM_CHANNEL_1..4
  ws2812b_rgb_t *pixels;       // num_leds long, app writes these
  uint32_t *dma_buf;           // WS2812B_DMA_LEN(num_leds) words, driver only
  uint16_t num_leds;
  uint8_t brightness;          // 0-255, applied at encode
  uint16_t current_limit_ma;   // 0 = off
  uint16_t last_estimate_ma;   // est draw of last frame after limiting
  volatile bool busy;          // dma running
  volatile uint32_t done_tick; // tick when last frame finished
} ws2812b_strip_t;

// registers the strip + sends an all off frame so the line gets driven low
HAL_StatusTypeDef ws2812b_init(ws2812b_strip_t *strip, TIM_HandleTypeDef *htim,
                               uint32_t channel, ws2812b_rgb_t *pixels,
                               uint32_t *dma_buf, uint16_t num_leds);

void ws2812b_set_pixel(ws2812b_strip_t *strip, uint16_t index, uint8_t r, uint8_t g, uint8_t b);
void ws2812b_fill(ws2812b_strip_t *strip, uint8_t r, uint8_t g, uint8_t b);
void ws2812b_clear(ws2812b_strip_t *strip);
void ws2812b_set_brightness(ws2812b_strip_t *strip, uint8_t brightness);
void ws2812b_set_current_limit(ws2812b_strip_t *strip, uint16_t limit_ma);

// true once last frame is done and reset time passed
bool ws2812b_is_ready(const ws2812b_strip_t *strip);

// encode + kick off dma, doesnt block. HAL_BUSY if not ready yet
HAL_StatusTypeDef ws2812b_show(ws2812b_strip_t *strip);

// call this from HAL_TIM_PWM_PulseFinishedCallback
void ws2812b_on_pulse_finished(TIM_HandleTypeDef *htim);

// the encoder, public so it can be tested on pc. returns est ma after limiting
uint16_t ws2812b_encode(const ws2812b_rgb_t *pixels, uint16_t num_leds,
                        uint8_t brightness, uint16_t current_limit_ma,
                        uint32_t *dma_buf);

#endif
