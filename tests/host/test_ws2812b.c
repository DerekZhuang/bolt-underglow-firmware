// host test for the ws2812b encoder, runs on pc w/ a fake hal
// gcc -I. -I../../firmware/UnderglowBoard/Core/Inc test_ws2812b.c ../../firmware/UnderglowBoard/Core/Src/ws2812b.c -o t && ./t
#include "ws2812b.h"
#include <stdio.h>
#include <assert.h>
uint32_t fake_tick=100; int dma_starts=0; uint16_t dma_len=0;
static uint8_t decode(const uint32_t *p){ uint8_t v=0; for(int i=0;i<8;i++){ assert(p[i]==16||p[i]==38); v=(uint8_t)(v<<1|(p[i]==38)); } return v; }
int main(void){
  ws2812b_rgb_t px[30]; uint32_t buf[WS2812B_DMA_LEN(30)];
  // grb order, msb first, tail zeros
  px[0]=(ws2812b_rgb_t){0xFF,0x00,0x81};
  ws2812b_encode(px,1,255,0,buf);
  assert(decode(buf)==0x00 && decode(buf+8)==0xFF && decode(buf+16)==0x81);
  assert(buf[24]==0 && buf[25]==0);
  // brightness
  ws2812b_encode(px,1,127,0,buf); assert(decode(buf+8)==127 && decode(buf+16)==64);
  ws2812b_encode(px,1,0,0,buf);   assert(decode(buf+8)==0 && decode(buf+16)==0);
  // current est + limit, 30 leds full white
  for(int i=0;i<30;i++) px[i]=(ws2812b_rgb_t){255,255,255};
  uint16_t e=ws2812b_encode(px,30,255,0,buf); printf("full white est %u mA\n",e); assert(e==1800);
  e=ws2812b_encode(px,30,255,900,buf); printf("limited to 900: est %u mA, channel %u\n",e,decode(buf)); assert(e<=900 && decode(buf)==127);
  e=ws2812b_encode(px,30,64,900,buf); printf("brightness 64 under limit: est %u mA, channel %u\n",e,decode(buf)); assert(decode(buf)==(255*65)>>8);
  // show(), busy + reset gating
  TIM_HandleTypeDef h={0}; ws2812b_strip_t s;
  assert(ws2812b_init(&s,&h,TIM_CHANNEL_2,px,buf,30)==HAL_OK && dma_starts==1 && dma_len==722);
  assert(ws2812b_show(&s)==HAL_BUSY);
  h.Channel=HAL_TIM_ACTIVE_CHANNEL_1; ws2812b_on_pulse_finished(&h); assert(s.busy);   // wrong channel, should ignore
  h.Channel=HAL_TIM_ACTIVE_CHANNEL_2; ws2812b_on_pulse_finished(&h); assert(!s.busy);
  assert(ws2812b_show(&s)==HAL_BUSY);            // reset time not up yet
  fake_tick+=2; assert(ws2812b_show(&s)==HAL_OK && dma_starts==2);
  assert(ws2812b_init(&s,&h,0x99,px,buf,30)==HAL_ERROR);
  puts("all tests passed"); return 0; }
