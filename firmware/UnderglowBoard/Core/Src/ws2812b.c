/**
 * ws2812b.c
 * WS2812B driver for the BOLT underglow board. See ws2812b.h for how it works.
 */
#include "ws2812b.h"
#include <stddef.h>

static ws2812b_strip_t *registered[WS2812B_MAX_STRIPS];

static uint32_t channel_to_active(uint32_t channel)
{
  switch (channel)
  {
    case TIM_CHANNEL_1: return HAL_TIM_ACTIVE_CHANNEL_1;
    case TIM_CHANNEL_2: return HAL_TIM_ACTIVE_CHANNEL_2;
    case TIM_CHANNEL_3: return HAL_TIM_ACTIVE_CHANNEL_3;
    case TIM_CHANNEL_4: return HAL_TIM_ACTIVE_CHANNEL_4;
    default:            return HAL_TIM_ACTIVE_CHANNEL_CLEARED;
  }
}

static inline uint32_t *encode_byte(uint32_t *p, uint8_t value)
{
  for (uint8_t mask = 0x80u; mask != 0u; mask >>= 1)
  {
    *p++ = (value & mask) ? WS2812B_TICKS_T1H : WS2812B_TICKS_T0H;
  }
  return p;
}

/* Current estimate in mA for raw channel sum at scale s (1 to 256, 256 = full). */
static uint32_t estimate_ma(uint32_t raw_sum, uint32_t scale)
{
  return (uint32_t)(((uint64_t)raw_sum * WS2812B_MA_PER_CHANNEL * scale) / (255u * 256u));
}

uint16_t ws2812b_encode(const ws2812b_rgb_t *pixels, uint16_t num_leds,
                        uint8_t brightness, uint16_t current_limit_ma,
                        uint32_t *dma_buf)
{
  /* scale 1 to 256: channel out = (channel * scale) >> 8.
   * 256 passes values through unchanged, 1 turns everything off.
   * Shift instead of divide: the Cortex-M0+ has no hardware divider. */
  uint32_t scale = (uint32_t)brightness + 1u;

  uint32_t raw_sum = 0u;
  for (uint16_t i = 0; i < num_leds; i++)
  {
    raw_sum += (uint32_t)pixels[i].r + pixels[i].g + pixels[i].b;
  }

  uint32_t est = estimate_ma(raw_sum, scale);
  if ((current_limit_ma != 0u) && (est > current_limit_ma))
  {
    scale = (uint32_t)(((uint64_t)scale * current_limit_ma) / est);
    if (scale == 0u)
    {
      scale = 1u;
    }
    est = estimate_ma(raw_sum, scale);
  }

  uint32_t *p = dma_buf;
  for (uint16_t i = 0; i < num_leds; i++)
  {
    /* WS2812B wants green, red, blue, most significant bit first. */
    p = encode_byte(p, (uint8_t)((pixels[i].g * scale) >> 8));
    p = encode_byte(p, (uint8_t)((pixels[i].r * scale) >> 8));
    p = encode_byte(p, (uint8_t)((pixels[i].b * scale) >> 8));
  }
  for (uint32_t i = 0; i < WS2812B_TAIL_SLOTS; i++)
  {
    *p++ = 0u;
  }

  return (est > 0xFFFFu) ? 0xFFFFu : (uint16_t)est;
}

HAL_StatusTypeDef ws2812b_init(ws2812b_strip_t *strip, TIM_HandleTypeDef *htim,
                               uint32_t channel, ws2812b_rgb_t *pixels,
                               uint32_t *dma_buf, uint16_t num_leds)
{
  if ((strip == NULL) || (htim == NULL) || (pixels == NULL) || (dma_buf == NULL) ||
      (num_leds == 0u) || (WS2812B_DMA_LEN(num_leds) > 0xFFFFu) ||
      (channel_to_active(channel) == HAL_TIM_ACTIVE_CHANNEL_CLEARED))
  {
    return HAL_ERROR;
  }

  uint32_t slot = WS2812B_MAX_STRIPS;
  for (uint32_t i = 0; i < WS2812B_MAX_STRIPS; i++)
  {
    if (registered[i] == strip)
    {
      slot = i;
      break;
    }
    if ((registered[i] == NULL) && (slot == WS2812B_MAX_STRIPS))
    {
      slot = i;
    }
  }
  if (slot == WS2812B_MAX_STRIPS)
  {
    return HAL_ERROR;
  }

  strip->htim = htim;
  strip->channel = channel;
  strip->pixels = pixels;
  strip->dma_buf = dma_buf;
  strip->num_leds = num_leds;
  strip->brightness = 255u;
  strip->current_limit_ma = 0u;
  strip->last_estimate_ma = 0u;
  strip->busy = false;
  strip->done_tick = HAL_GetTick() - WS2812B_RESET_MS;
  registered[slot] = strip;

  /* Sending an all-off frame starts the channel, after which the line stays
   * driven low at 0% duty. Until this runs the pin is not driven, so keep the
   * pull-down on the data line in the schematic. */
  ws2812b_clear(strip);
  return ws2812b_show(strip);
}

void ws2812b_set_pixel(ws2812b_strip_t *strip, uint16_t index, uint8_t r, uint8_t g, uint8_t b)
{
  if (index < strip->num_leds)
  {
    strip->pixels[index].r = r;
    strip->pixels[index].g = g;
    strip->pixels[index].b = b;
  }
}

void ws2812b_fill(ws2812b_strip_t *strip, uint8_t r, uint8_t g, uint8_t b)
{
  for (uint16_t i = 0; i < strip->num_leds; i++)
  {
    strip->pixels[i].r = r;
    strip->pixels[i].g = g;
    strip->pixels[i].b = b;
  }
}

void ws2812b_clear(ws2812b_strip_t *strip)
{
  ws2812b_fill(strip, 0u, 0u, 0u);
}

void ws2812b_set_brightness(ws2812b_strip_t *strip, uint8_t brightness)
{
  strip->brightness = brightness;
}

void ws2812b_set_current_limit(ws2812b_strip_t *strip, uint16_t limit_ma)
{
  strip->current_limit_ma = limit_ma;
}

bool ws2812b_is_ready(const ws2812b_strip_t *strip)
{
  return (!strip->busy) && ((HAL_GetTick() - strip->done_tick) >= WS2812B_RESET_MS);
}

HAL_StatusTypeDef ws2812b_show(ws2812b_strip_t *strip)
{
  if (!ws2812b_is_ready(strip))
  {
    return HAL_BUSY;
  }

  /* The DMA buffer is only touched while no transfer is running. */
  strip->last_estimate_ma = ws2812b_encode(strip->pixels, strip->num_leds,
                                           strip->brightness, strip->current_limit_ma,
                                           strip->dma_buf);

  strip->busy = true;
  HAL_StatusTypeDef status = HAL_TIM_PWM_Start_DMA(strip->htim, strip->channel, strip->dma_buf,
                                                   (uint16_t)WS2812B_DMA_LEN(strip->num_leds));
  if (status != HAL_OK)
  {
    strip->busy = false;
  }
  return status;
}

void ws2812b_on_pulse_finished(TIM_HandleTypeDef *htim)
{
  /* In DMA normal mode the HAL sets the channel back to READY but leaves the
   * output and counter running, so CCR stays at the last value written (0)
   * and the line is held low until the next frame. */
  for (uint32_t i = 0; i < WS2812B_MAX_STRIPS; i++)
  {
    ws2812b_strip_t *s = registered[i];
    if ((s != NULL) && (s->htim == htim) && (channel_to_active(s->channel) == htim->Channel))
    {
      s->done_tick = HAL_GetTick();
      s->busy = false;
    }
  }
}
