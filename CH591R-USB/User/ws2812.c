#include "CH59x_common.h"
#include "ws2812.h"

#define NOW     (*(volatile uint32_t *)&SysTick->CNT)

/* In clocks of 60 MHz. A 0 is high for 0.25 us, a 1 for 0.8 us. */
#define T_ONE   40
#define T_BIT   75

static uint32_t led;

void ws2812_init(uint32_t pin)
{
    led = pin;
    SysTick->CTLR = SysTick_CTLR_STCLK | SysTick_CTLR_STE;
    GPIOA_ResetBits(pin);
    GPIOA_ModeCfg(pin, GPIO_ModeOut_PP_5mA);
    mDelayuS(300);
}

__HIGH_CODE
void ws2812_send(const uint8_t *grb, uint32_t size)
{
    uint32_t irq = __risc_v_disable_irq(), high = R32_PA_OUT | led, low = high & ~led, t = NOW;
    while(size--)
    {
        uint32_t byte = *grb++;
        for(uint32_t bit = 0x80; bit; bit >>= 1)
        {
            uint32_t one = byte & bit;
            while(NOW - t < T_BIT);
            t = NOW;
            R32_PA_OUT = high;
            if(one)
                while(NOW - t < T_ONE);
            else
                __asm__ volatile("nop\nnop\nnop\nnop\nnop\nnop");
            R32_PA_OUT = low;
        }
    }
    __risc_v_enable_irq(irq);
    mDelayuS(300);                  /* takes over the colours */
}
