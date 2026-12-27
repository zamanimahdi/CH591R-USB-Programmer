/* See usb_boot.h. A USB serial port (CDC ACM) that also takes the usual request to start the bootloader:
 * the port is set to 1200 baud and closed (DTR goes off). */
#include "CH59x_common.h"
#include "usb_boot.h"

#define VENDOR      0x1A86
#define PRODUCT     0x8040
#define SERIAL_TAG  "WCHBOOT"       /* WCH-Programmer knows the board by this start of the USB serial number */
#define TOUCH_BAUD  1200
#define MARK        0xB7            /* in R8_GLOB_RESET_KEEP, which keeps its value over a software reset */
#define EP0_SIZE    64
#define EP_SIZE     64
#define RX_SIZE     256             /* powers of two */
#define TX_SIZE     512

/* ------------------------------------------------------------------------------ factory bootloader */
/* The bootloader is in ROM at 0x78000. After a reset it copies itself to RAM and looks at the boot pin. Here it is
 * copied in the same way, but some instructions of the copy are changed:
 *   - the check of the boot pin is skipped,
 *   - two address limits: they would refuse to read the configuration and the unique ID at 0x7E000 - 0x7FFFF.
 *     The limit for writing there stays: the configuration can only be changed after a start with the boot pin,
 *   - such a change is refused at once. The original erases the program first and fails afterwards,
 *   - a length for erasing the data flash is cut to 18 bits. The original does not notice when it overflows and
 *     would erase far more.
 * The addresses fit one version of the ROM only (02.30), so its contents are checked first.
 * The idea and the addresses of copy and entry come from ch32fun (MIT licence, Copyright (c) 2023-2024 CNLohr and
 * others), jump_isprom(). */
#define ROM_CODE    0x00078094
#define ROM_SIZE    0x2500
#define ROM_HASH    0x53806B83
#define ROM_RAM     0x20003800
#define ROM_BSS     0x20005CB8
#define ROM_BSS_SIZE 0x564

__attribute__((noinline)) static int rom_known(void)
{
    uint32_t h = 0x811C9DC5;
    for(uint32_t at = ROM_CODE; at < ROM_CODE + ROM_SIZE; at += 4)
        h = (h ^ *(const volatile uint32_t *)at) * 0x01000193;
    return h == ROM_HASH;
}

/* Only from an interrupt: WCH's startup code runs main() in user mode, where mepc and mret are not allowed.
 * Runs from flash and does not use RAM: the copy replaces nearly everything from ROM_RAM on. */
__attribute__((noreturn, noinline)) static void start_rom(void)
{
    __asm__ volatile(
        ".option push\n.option norelax\n"
        "1: lw t0, 0(%[from])\n sw t0, 0(%[to])\n"
        "addi %[from], %[from], 4\n addi %[to], %[to], 4\n bltu %[from], %[end], 1b\n"
        "li t0, 0x2000507E\n li t1, 0xA449\n sh t1, 0(t0)\n"       /* j 0x20005300: as if the pin was held */
        "li t0, 0x200056B2\n li t1, 0xA019\n sh t1, 0(t0)\n"       /* j +6: the higher limit */
        "li t0, 0x2000572A\n sh t1, 0(t0)\n"
        "li t0, 0x2000426C\n li t1, 0x5579\n sh t1, 0(t0)\n"       /* li a0, -2: changing the configuration fails */
        "li t1, 0xA05D\n sh t1, 2(t0)\n"                           /* j 0x20004314 */
        "li t0, 0x2000409A\n li t1, 1\n sh t1, 0(t0)\n sh t1, 4(t0)\n"  /* nop: the upper 16 bits of the KB count */
        "2: sw zero, 0(%[bss])\n addi %[bss], %[bss], 4\n bltu %[bss], %[bend], 2b\n"
        "fence.i\n"
        "li gp, 0x200064B0\n"
        "li sp, 0x20006800\n"                                       /* end of the RAM */
        "li t0, 0x20004E8A\n csrw mepc, t0\n"
        "li t0, 0x80\n csrs mstatus, t0\n"
        "mret\n"                                                    /* also ends the interrupt */
        ".option pop\n"
        :
        : [from] "r"(ROM_CODE), [to] "r"(ROM_RAM), [end] "r"(ROM_CODE + ROM_SIZE),
          [bss] "r"(ROM_BSS), [bend] "r"(ROM_BSS + ROM_BSS_SIZE)
        : "t0", "t1", "memory");
    __builtin_unreachable();
}

__HIGH_CODE
static void usb_off(void)
{
    R8_USB_INT_EN = 0;
    R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_IE | RB_PIN_USB_DP_PU);
    R8_UDEV_CTRL = 0;
    R8_USB_CTRL = RB_UC_RESET_SIE | RB_UC_CLR_ALL;
    R8_USB_CTRL = 0;
}

/* The reset gives the bootloader a chip without running timers, DMA or radio. */
__HIGH_CODE
void usb_boot_enter(void)
{
    __risc_v_disable_irq();
    usb_off();
    R8_GLOB_RESET_KEEP = MARK;
    SYS_ResetExecute();
    while(1);
}

__INTERRUPT
__HIGH_CODE
void HardFault_Handler(void)
{
#if USB_BOOT_ON_CRASH
    usb_boot_enter();
#else
    SYS_ResetExecute();
    while(1);
#endif
}

/* The startup code would stop in an endless loop for these. */
__attribute__((alias("HardFault_Handler"))) void NMI_Handler(void);
__attribute__((alias("HardFault_Handler"))) void Ecall_M_Mode_Handler(void);
__attribute__((alias("HardFault_Handler"))) void Ecall_U_Mode_Handler(void);
__attribute__((alias("HardFault_Handler"))) void Break_Point_Handler(void);

/* ------------------------------------------------------------------------------ USB descriptors */
static const uint8_t device_descr[18] = {
    18, 1, 0x10, 0x01, 2, 0, 0, EP0_SIZE,
    VENDOR & 0xFF, VENDOR >> 8, PRODUCT & 0xFF, PRODUCT >> 8, 0x00, 0x01, 1, 2, 3, 1,
};

static const uint8_t config_descr[67] = {
    9, 2, 67, 0, 2, 1, 0, 0x80, 100,            /* bus powered, 200 mA */
    9, 4, 0, 0, 1, 2, 2, 1, 0,                  /* interface 0: communication, ACM */
    5, 0x24, 0x00, 0x10, 0x01,
    5, 0x24, 0x01, 0x00, 1,
    4, 0x24, 0x02, 0x02,
    5, 0x24, 0x06, 0, 1,
    7, 5, 0x81, 3, 8, 0, 16,                    /* EP1 IN, notifications (none are sent) */
    9, 4, 1, 0, 2, 0x0A, 0, 0, 0,               /* interface 1: data */
    7, 5, 0x02, 2, EP_SIZE, 0, 0,
    7, 5, 0x82, 2, EP_SIZE, 0, 0,
};

static const char *const strings[] = {"zamanimahdi", "CH591R USB"};
static char serial_text[24];                    /* SERIAL_TAG and the unique ID in hexadecimal */

/* ------------------------------------------------------------------------------ state */
static __attribute__((aligned(4))) uint8_t ep0[EP0_SIZE], ep1[8], ep2[2 * EP_SIZE];     /* EP2: OUT, then IN */
static uint8_t string_descr[2 + 2 * sizeof(serial_text)];
static uint8_t line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0, 0, 8};                      /* 115200 8N1 */
static const uint8_t *send;                     /* rest of a control answer */
static uint16_t send_left;
static uint8_t request, address, dtr;
static volatile uint8_t configured, enter, start, tx_busy, rx_held, ep0_more;
static uint8_t rx[RX_SIZE], tx[TX_SIZE];
static volatile uint16_t rx_in, rx_out, tx_in, tx_out;

#define EP0_IDLE   (UEP_R_RES_ACK | UEP_T_RES_NAK)

/* The data toggles are changed in the interrupt and not by RB_UEP_AUTO_TOG: the hardware must not write to a control
 * register while the program changes it. */

/* ------------------------------------------------------------------------------ data */
/* Called with interrupts off or from the USB interrupt, which no other one can interrupt. */
__HIGH_CODE
static void tx_next(void)
{
    uint32_t n = 0;
    while(n < EP_SIZE && tx_out != tx_in)
        ep2[EP_SIZE + n++] = tx[tx_out++ % TX_SIZE];
    /* A full packet is followed by an empty one, else the computer waits for more. */
    if(n || tx_busy == 2)
    {
        tx_busy = n == EP_SIZE ? 2 : 1;
        R8_UEP2_T_LEN = n;
        R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_ACK;
    }
    else
        tx_busy = 0;
}

int usb_serial_open(void)
{
    return configured && dtr;
}

int usb_serial_write(const void *data, int size)
{
    const uint8_t *p = data;
    int n = 0;
    uint32_t irq = __risc_v_disable_irq();
    if(usb_serial_open())
    {
        while(n < size && (uint16_t)(tx_in - tx_out) < TX_SIZE)
            tx[tx_in++ % TX_SIZE] = p[n++];
        if(!tx_busy)
            tx_next();
    }
    __risc_v_enable_irq(irq);
    return n;
}

int usb_serial_print(const char *text)
{
    int n = 0;
    while(text[n])
        n++;
    return usb_serial_write(text, n);
}

int usb_serial_read(void)
{
    int c = -1;
    uint32_t irq = __risc_v_disable_irq();
    if(rx_in != rx_out)
        c = rx[rx_out++ % RX_SIZE];
    if(rx_held && (uint16_t)(rx_in - rx_out) <= RX_SIZE - EP_SIZE)
    {
        rx_held = 0;
        R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_ACK;
    }
    __risc_v_enable_irq(irq);
    return c;
}

/* ------------------------------------------------------------------------------ control requests */
__HIGH_CODE
static void endpoints_reset(void)
{
    R8_UEP0_CTRL = EP0_IDLE;
    R8_UEP1_CTRL = UEP_T_RES_NAK;
    R8_UEP2_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    rx_in = rx_out = tx_in = tx_out = 0;
    tx_busy = rx_held = 0;
}

__HIGH_CODE
static void ep0_send(void)
{
    uint32_t n = send_left < EP0_SIZE ? send_left : EP0_SIZE;
    for(uint32_t i = 0; i < n; i++)
        ep0[i] = send[i];
    send += n;
    send_left -= n;
    ep0_more = n == EP0_SIZE;                   /* then another packet follows, empty if nothing is left */
    R8_UEP0_T_LEN = n;
}

__HIGH_CODE
static int answer(const void *data, uint32_t size, uint32_t wanted)
{
    send = data;
    send_left = size < wanted ? size : wanted;
    return 1;
}

__HIGH_CODE
static int descriptor(uint32_t type, uint32_t index, uint32_t wanted)
{
    if(type == 1)
        return answer(device_descr, sizeof(device_descr), wanted);
    if(type == 2)
        return answer(config_descr, sizeof(config_descr), wanted);
    if(type != 3 || index > 3)
        return 0;
    uint32_t n = 2;
    if(index == 0)
    {
        string_descr[2] = 0x09;                 /* English */
        string_descr[3] = 0x04;
        n = 4;
    }
    else
        for(const char *s = index == 3 ? serial_text : strings[index - 1]; *s && n < sizeof(string_descr); s++)
        {
            string_descr[n++] = *s;
            string_descr[n++] = 0;
        }
    string_descr[0] = n;
    string_descr[1] = 3;
    return answer(string_descr, n, wanted);
}

__HIGH_CODE
static volatile uint8_t *ep_ctrl(uint32_t ep)
{
    return ep == 0x81 ? &R8_UEP1_CTRL : (ep & 0x7F) == 2 ? &R8_UEP2_CTRL : 0;
}

/* Returns 0 for a request that is not supported. */
__HIGH_CODE
static int setup(void)
{
    static uint8_t reply[2];
    uint32_t type = ep0[0], value = ep0[2] | ep0[3] << 8, index = ep0[4] | ep0[5] << 8, length = ep0[6] | ep0[7] << 8;
    volatile uint8_t *ctrl;

    request = ep0[1];
    send_left = 0;
    reply[0] = reply[1] = 0;
    switch(type << 8 | request)
    {
    case 0x8006:                                /* get descriptor */
        return descriptor(value >> 8, value & 0xFF, length);
    case 0x0005:                                /* set address: takes effect after the answer */
        address = value & 0x7F;
        return 1;
    case 0x8008:                                /* get configuration */
        reply[0] = configured;
        return answer(reply, 1, length);
    case 0x0009:                                /* set configuration */
        if(value > 1)
            return 0;
        endpoints_reset();
        configured = value;
        return 1;
    case 0x8000: case 0x8100:                   /* get status */
        return answer(reply, 2, length);
    case 0x8200:
        if(index & 0x7F)
        {
            if(!(ctrl = ep_ctrl(index)))
                return 0;
            reply[0] = index & 0x80 ? (*ctrl & MASK_UEP_T_RES) == UEP_T_RES_STALL
                                    : (*ctrl & MASK_UEP_R_RES) == UEP_R_RES_STALL;
        }
        return answer(reply, 2, length);
    case 0x810A:                                /* get interface */
        return answer(reply, 1, length);
    case 0x010B:                                /* set interface */
        return value == 0;
    case 0x0201:                                /* clear the halt of an endpoint */
        if(value || !(ctrl = ep_ctrl(index)))
            return 0;
        if(index & 0x80)
        {
            *ctrl = (*ctrl & ~(RB_UEP_T_TOG | MASK_UEP_T_RES)) | UEP_T_RES_NAK;
            if(index == 0x82)
            {
                tx_busy = 0;
                tx_next();
            }
        }
        else
            *ctrl = (*ctrl & ~(RB_UEP_R_TOG | MASK_UEP_R_RES)) | (rx_held ? UEP_R_RES_NAK : UEP_R_RES_ACK);
        return 1;
    case 0x0203:                                /* halt an endpoint */
        if(value || !(ctrl = ep_ctrl(index)))
            return 0;
        *ctrl |= index & 0x80 ? UEP_T_RES_STALL : UEP_R_RES_STALL;
        return 1;
    case 0x2120:                                /* set line coding: the data follow */
        return length == sizeof(line_coding);
    case 0xA121:                                /* get line coding */
        return answer(line_coding, sizeof(line_coding), length);
    case 0x2122:                                /* set control line state */
        if(dtr && !(value & 1) && (line_coding[0] | line_coding[1] << 8) == TOUCH_BAUD
           && !line_coding[2] && !line_coding[3])
            enter = 1;                          /* after the answer */
        dtr = value & 1;
        if(!dtr)
            tx_out = tx_in;                     /* nobody will read it */
        return 1;
    case 0x2123:                                /* send break */
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------------------ interrupt */
__HIGH_CODE
static void transfer(uint32_t token)
{
    uint32_t n = R8_USB_RX_LEN;

    switch(token)
    {
    case UIS_TOKEN_IN | 0:
        if(address)
        {
            R8_USB_DEV_AD = address;
            address = 0;
        }
        if(enter)
            usb_boot_enter();
        if(ep0_more)
        {
            ep0_send();
            R8_UEP0_CTRL ^= RB_UEP_T_TOG;
        }
        else
            R8_UEP0_CTRL = (R8_UEP0_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
        break;
    case UIS_TOKEN_OUT | 0:
        if(!(R8_USB_INT_FG & RB_U_TOG_OK))
            break;
        if(request == 0x20 && n == sizeof(line_coding))
            for(uint32_t i = 0; i < n; i++)
                line_coding[i] = ep0[i];
        request = 0;
        break;
    case UIS_TOKEN_IN | 1:
        R8_UEP1_CTRL = ((R8_UEP1_CTRL ^ RB_UEP_T_TOG) & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
        break;
    case UIS_TOKEN_IN | 2:
        R8_UEP2_CTRL = ((R8_UEP2_CTRL ^ RB_UEP_T_TOG) & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
        tx_next();
        break;
    case UIS_TOKEN_OUT | 2:
        if(!(R8_USB_INT_FG & RB_U_TOG_OK))
            break;
        R8_UEP2_CTRL ^= RB_UEP_R_TOG;
        for(uint32_t i = 0; i < n; i++)
            rx[rx_in++ % RX_SIZE] = ep2[i];
        if((uint16_t)(rx_in - rx_out) > RX_SIZE - EP_SIZE)
        {
            rx_held = 1;
            R8_UEP2_CTRL = (R8_UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_NAK;
        }
        break;
    }
}

__INTERRUPT
__HIGH_CODE
void USB_IRQHandler(void)
{
    uint32_t flag;

    if(start)
    {
        PFIC_DisableIRQ(USB_IRQn);
        start_rom();
    }
    flag = R8_USB_INT_FG;
    if(flag & RB_UIF_TRANSFER)
    {
        uint32_t st = R8_USB_INT_ST;
        if((st & MASK_UIS_TOKEN) != MASK_UIS_TOKEN)
        {
            transfer(st & (MASK_UIS_TOKEN | MASK_UIS_ENDP));
            R8_USB_INT_FG = RB_UIF_TRANSFER;
        }
        if(R8_USB_INT_ST & RB_UIS_SETUP_ACT)
        {
            address = enter = 0;
            R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_NAK;
            if(setup())
            {
                ep0_send();                     /* without data: the empty answer */
                R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
            }
            else
                R8_UEP0_CTRL = RB_UEP_R_TOG | RB_UEP_T_TOG | UEP_R_RES_STALL | UEP_T_RES_STALL;
            R8_USB_INT_FG = RB_UIF_TRANSFER;
        }
    }
    else if(flag & RB_UIF_BUS_RST)
    {
        R8_USB_DEV_AD = 0;
        address = enter = configured = dtr = 0;
        endpoints_reset();
        R8_USB_INT_FG = RB_UIF_BUS_RST;
    }
    else
        R8_USB_INT_FG = flag;
}

/* ------------------------------------------------------------------------------ start */
void usb_boot_init(void)
{
    static __attribute__((aligned(4))) uint8_t uid[8];
    uint32_t n = 0;

    PFIC_DisableIRQ(USB_IRQn);
    usb_off();
    if(R8_GLOB_RESET_KEEP == MARK)
    {
        R8_GLOB_RESET_KEEP = 0;                 /* the next reset starts the program again */
        if(rom_known())                         /* else the program just runs on: use the boot pin */
        {
            SetSysClock(CLK_SOURCE_PLL_48MHz);  /* what the bootloader expects */
            mDelaymS(60);                       /* the computer must notice that the serial port is gone */
            start = 1;
            PFIC_EnableIRQ(USB_IRQn);
            PFIC_SetPendingIRQ(USB_IRQn);
            while(1);
        }
    }

    GET_UNIQUE_ID(uid);
    for(const char *s = SERIAL_TAG; *s; s++)
        serial_text[n++] = *s;
    for(uint32_t i = 0; i < 16; i++)
        serial_text[n++] = "0123456789ABCDEF"[uid[i / 2] >> (i & 1 ? 0 : 4) & 15];

    mDelaymS(5);
    R8_UEP4_1_MOD = RB_UEP1_TX_EN;
    R8_UEP2_3_MOD = RB_UEP2_RX_EN | RB_UEP2_TX_EN;
    R8_UEP567_MOD = 0;
    R16_UEP0_DMA = (uint16_t)(uint32_t)ep0;
    R16_UEP1_DMA = (uint16_t)(uint32_t)ep1;
    R16_UEP2_DMA = (uint16_t)(uint32_t)ep2;
    endpoints_reset();
    R8_USB_DEV_AD = 0;
    R8_USB_CTRL = RB_UC_DEV_PU_EN | RB_UC_INT_BUSY | RB_UC_DMA_EN;
    R16_PIN_ANALOG_IE |= RB_PIN_USB_IE | RB_PIN_USB_DP_PU;
    R8_USB_INT_FG = 0xFF;
    R8_UDEV_CTRL = RB_UD_PD_DIS | RB_UD_PORT_EN;
    R8_USB_INT_EN = RB_UIE_SUSPEND | RB_UIE_BUS_RST | RB_UIE_TRANSFER;

    /* USB can interrupt all other interrupts, so a handler that hangs or is missing does not lock the board. */
    for(uint32_t i = SysTick_IRQn; i < 64; i++)
        PFIC_SetPriority(i, 0x80);
    PFIC_SetPriority(USB_IRQn, 0);
    PFIC_EnableIRQ(USB_IRQn);
}
