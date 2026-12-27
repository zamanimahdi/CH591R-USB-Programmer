/* Reprogramming over USB without the BOOT button, and a USB serial port for the program.
 *
 * Add usb_boot.c and usb_boot.h to any CH591 / CH592 project and call usb_boot_init() in main(), right after
 * SetSysClock(). From then on WCH-Programmer starts the factory bootloader by itself, even while the program is
 * stuck in a loop, also in the handler of another interrupt. The module owns the USB port, its interrupt, the
 * handlers of HardFault, NMI, Ecall and Break_Point, and R8_GLOB_RESET_KEEP.
 *
 * usb_boot_init() gives all other interrupts the lower priority 0x80. Keep bit 7 set if you change a priority.
 *
 * Connect the board once with BOOT held if the program
 *   - switches interrupts off for good, or changes the USB port or its pins,
 *   - stops before usb_boot_init(),
 *   - overwrites its own memory, for example by a function that calls itself without end.
 * Changing the configuration of the chip needs BOOT as well.
 */
#ifndef USB_BOOT_H
#define USB_BOOT_H

#include <stdint.h>

/* 1: a crash (hard fault) ends in the bootloader, so that a new program can be loaded.
 * 0: a crash restarts the program. */
#ifndef USB_BOOT_ON_CRASH
#define USB_BOOT_ON_CRASH  1
#endif

/* Call once, after SetSysClock(). The system clock must not be the 32 kHz one. */
void usb_boot_init(void);

/* Restart into the factory bootloader. Does not return. */
void usb_boot_enter(void);

/* Whether a program on the computer has the serial port open. */
int usb_serial_open(void);

/* These functions may be called from main() and from interrupts.
 *
 * Send to the computer. Never waits: returns the number of bytes taken, 0 while nobody has the port open. */
int usb_serial_write(const void *data, int size);
int usb_serial_print(const char *text);

/* One received byte, or -1. */
int usb_serial_read(void);

#endif
