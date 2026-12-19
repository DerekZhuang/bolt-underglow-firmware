// fake hal, just enough for ws2812b.c to build on pc
#pragma once
#include <stdint.h>
typedef enum { HAL_OK=0, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { uint32_t Channel; } TIM_HandleTypeDef;
#define TIM_CHANNEL_1 0x0u
#define TIM_CHANNEL_2 0x4u
#define TIM_CHANNEL_3 0x8u
#define TIM_CHANNEL_4 0xCu
#define HAL_TIM_ACTIVE_CHANNEL_1 0x01u
#define HAL_TIM_ACTIVE_CHANNEL_2 0x02u
#define HAL_TIM_ACTIVE_CHANNEL_3 0x04u
#define HAL_TIM_ACTIVE_CHANNEL_4 0x08u
#define HAL_TIM_ACTIVE_CHANNEL_CLEARED 0x00u
extern uint32_t fake_tick; extern int dma_starts; extern uint16_t dma_len;
static inline uint32_t HAL_GetTick(void){ return fake_tick; }
static inline HAL_StatusTypeDef HAL_TIM_PWM_Start_DMA(TIM_HandleTypeDef*h,uint32_t c,const uint32_t*d,uint16_t n){(void)h;(void)c;(void)d;dma_starts++;dma_len=n;return HAL_OK;}
