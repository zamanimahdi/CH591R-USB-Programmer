/* One or more WS2812 LEDs on a pin of port A. Needs a system clock of 60 MHz. Uses SysTick as a clock. */
#ifndef WS2812_H
#define WS2812_H

#include <stdint.h>

void ws2812_init(uint32_t pin);

/* 3 bytes per LED: green, red, blue. Interrupts are off for 30 us per LED. */
void ws2812_send(const uint8_t *grb, uint32_t size);

#endif
