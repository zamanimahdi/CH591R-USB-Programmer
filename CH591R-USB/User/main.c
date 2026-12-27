/* Blinks the RGB LED (WS2812) of the CH591R breakout board and prints a line over the USB serial port.
 * Connect PA12 to DI with a jumper. */
#include "CH59x_common.h"
#include "usb_boot.h"
#include "ws2812.h"

#define ON_MS   50
#define OFF_MS  450

/* Green, red, blue: 0 - 255 */
static const uint8_t red[3] = {0, 60, 0};
static const uint8_t off[3] = {0, 0, 0};

int main(void)
{
    SetSysClock(CLK_SOURCE_PLL_60MHz);
    usb_boot_init();                        /* keep this line: programming over USB without the BOOT button */
    ws2812_init(GPIO_Pin_12);

    while(1)
    {
        ws2812_send(red, 3);
        usb_serial_print("LED on\r\n");
        mDelaymS(ON_MS);

        ws2812_send(off, 3);
        usb_serial_print("LED off\r\n");
        mDelaymS(OFF_MS);
    }
}
