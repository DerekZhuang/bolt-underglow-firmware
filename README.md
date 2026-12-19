# BOLT Underglow Board Firmware

firmware for the underglow led board on the BOLT (virginia tech) electric motorcycle. drives the addressable strips (5V or 12V) and talks to the rest of the bike over can.

**Status:** board still in design, fab planned for start of spring 2027. firmware has the led driver + can rx in, not run on real hardware yet

## Hardware

| Part | Detail |
|---|---|
| MCU | STM32C092RCT6 (cortex-m0+, 48mhz, lqfp64), same mcu as the rest of the bike |
| Clock | internal HSI48, no crystal |
| Strips | plan is 2 underglow (50cm) + 2 side streamers (60cm). 5V ws2812b on J2/J4, 12V option on J3/J5 (12V strip type tbd). only one voltage at a time, never both (on silkscreen) |
| LED data | LED1-4_DATA on PA0-PA3 (tim2 ch1-4 + dma), through a level shifter. which net goes to which connector still tbd |
| CAN | FDCAN1 on PA11/PA12, MCP2562FD transceiver, 500 kbps. might move to PD0/PD1 (CAN-Sim uses those, need to ask) |
| Debug | swd, 10 pin |
| PCB | altium, 4 layer |

## Photos

altium screenshots/renders, no real board yet

**MCU sheet** (STM32C092RCT6, decoupling, led data, can, swd, reset)

![MCU schematic sheet](docs/images/mcu-schematic.png)

**PCB layout**

![PCB layout in Altium](docs/images/pcb-layout.png)

**3D render**

![3D render of the underglow board](docs/images/pcb-3d-render.png)

## What works so far

- ws2812b driver: tim2 pwm fed by dma, no bit banging. 60 ticks/bit at 48mhz, t0h 16 ticks (333ns), t1h 38 (792ns). data line held low between frames, >=1ms reset between frames
- per strip brightness + current limit. limiter estimates draw (60ma/led full white) and dims the frame to stay under it. full white is ~1.8A per 30 led strip so this is what keeps the buck/harness happy
- bringup pattern on strips 1 + 2: red, green, blue, white, then one dot walking down the strip
- can at 500 kbps, same as CAN-Sim and the orion bms default. 1 + 83 + 12 tq, 87.5% sample point, sjw 12 (max) since every board on the bike runs on hsi
- can rx: interrupt + fifo0 callback, filter takes every std id for now, stores last frame + count + time

## Custom vs CubeMX

- cubemx generated: clock tree, pins, peripheral init, `Drivers/`
- custom: `Core/Src/ws2812b.c` + `Core/Inc/ws2812b.h`, the `USER CODE` blocks in `main.c` (strip setup, bringup pattern, can filter/start, rx callback), `tests/host/`
- can bit timing + filter count are set in the .ioc too so regenerating doesnt wipe them

## Build + flash

- STM32CubeMX 6.18.1, STM32Cube FW_C0 V1.4.1
- open `firmware/UnderglowBoard/STM32CubeIDE` in cubeide, build, flash with st-link over swd
- also builds with plain arm-none-eabi-gcc 13.2

## Testing

- `tests/host/`: pc test for the encoder w/ a fake hal. checks grb order + bit encoding, brightness, current est/limit (30 leds full white = 1.8A), busy + reset handling. all passing
  ```
  cd tests/host
  gcc -I. -I../../firmware/UnderglowBoard/Core/Inc test_ws2812b.c ../../firmware/UnderglowBoard/Core/Src/ws2812b.c -o t && ./t
  ```
- nothing on real hardware yet

## TODO

- [ ] scope PA0 once theres a board (1.25us period, ~333/792ns highs)
- [ ] get our can id from the CAN cheat sheet, narrow the filter, write the message parsing
- [ ] fallback if can goes quiet (default pattern or off)
- [ ] strips 3 + 4 (side streamers)
- [ ] PA11/PA12 vs PD0/PD1 for can
- [ ] check can across temp, everything is on hsi48 (~±1% drift)
- [ ] measure real strip current, update `WS2812B_MA_PER_CHANNEL`
- [ ] if we go 180 led/m fcob, switch dma to halfword (word buffers eat 96 bytes/led)
- [ ] effects, watchdog

## Layout

```
firmware/UnderglowBoard/    cubeide project (.ioc included)
tests/host/                 pc tests for the led driver
docs/images/                schematic, layout, render
```

## Credits

part of BOLT at virginia tech. board + firmware by Ziheng "Derek" Zhuang, lead: Alex Bloom. license tbd
