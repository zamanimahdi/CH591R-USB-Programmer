# CH591R USB Programmer — flash the WCH CH591R over USB without the BOOT button

**English** | [فارسی](#persian)

Windows programmer and example firmware for the **WCH CH591R** RISC-V Bluetooth LE microcontroller. Hold the BOOT button once, for the first upload. After that you choose a `.hex` file and press **Start programming**: no button, no unplugging, no external programmer. An upload takes about a second.

By **mahdi zamani**.

[**Download WCH-Programmer.exe for Windows**](../../releases/latest)

![CH591R USB programmer for Windows, dark theme: file, wiring of the CH591R and Start programming button](docs/ch591r-usb-programmer-dark.png)

## Features

- **USB programming without the BOOT button** for programs that contain the small `usb_boot` module.
- **A simple alternative to WCHISPStudio** for the CH591R, laid out like STM32CubeProgrammer. It uses the factory bootloader (ISP) of the chip.
- Programs `.hex`, `.bin`, `.elf` and `.s19` files, verifies them and starts them.
- **Automatic mode** for production: programs and counts each board as it is connected.
- Reads, edits and writes the 32 KB data flash.
- USB or a 3.3 V USB-to-serial adapter.
- Light and dark theme, and a command line for scripts.
- **Example code**: WS2812 LED blinker and a USB serial port (CDC) for the CH591R.

## What is in this repository

| Path | Contents |
|---|---|
| [`WCH-Programmer.exe`](WCH-Programmer.exe) | Windows program, a single file without an installer |
| [`CH591R-USB/`](CH591R-USB) | Firmware project in C for MounRiver Studio or GCC |
| [`CH591R-USB/release/CH591R-USB.hex`](CH591R-USB/release/CH591R-USB.hex) | The LED blinker, ready to program |

## Quick start: how to program the CH591R over USB

### 1. Install the USB driver

Install WCH's **CH372 / CH375** driver. WCHISPStudio installs it too.

### 2. First upload, with the BOOT button

1. Unplug the board.
2. Hold **BOOT** and plug in the USB cable.
3. Open `WCH-Programmer.exe` and choose the port **USB**.
4. Choose `CH591R-USB.hex` with **Browse...**.
5. Press **Start programming** in the right column.

### 3. Every upload after that, without the button

Choose the new file and press **Start programming**. The program starts the bootloader of the board, writes the file and runs it.

## LED blinker example (WS2812)

The RGB LED of the CH591R breakout board blinks red: 50 ms on, 450 ms off. Change `ON_MS`, `OFF_MS` and `red` at the start of [`main.c`](CH591R-USB/User/main.c).

> [!IMPORTANT]
> The LED is not connected to the microcontroller. Connect pin **PA12** to pin **DI** with a wire or jumper. If the LED stays on one colour, the wire has lost contact.

The board is also a USB serial port and sends `LED on` and `LED off`.

## Add button-free USB programming to your own CH591R project

Copy `usb_boot.c` and `usb_boot.h` from [`CH591R-USB/User`](CH591R-USB/User) into your project:

```c
#include "CH59x_common.h"
#include "usb_boot.h"

int main(void)
{
    SetSysClock(CLK_SOURCE_PLL_60MHz);
    usb_boot_init();                    // right after the clock is set

    while(1)
    {
        usb_serial_print("hello\r\n");
        mDelaymS(1000);
    }
}
```

| Function | Purpose |
|---|---|
| `usb_boot_init()` | Starts USB and makes the board programmable without the button |
| `usb_serial_print(text)` | Sends text to the computer |
| `usb_serial_write(data, size)` | Sends data; returns the number of bytes taken |
| `usb_serial_read()` | One received byte, or `-1` |
| `usb_serial_open()` | Whether the serial port is open on the computer |
| `usb_boot_enter()` | Restarts into the bootloader from your program |

The module uses the USB port, its interrupt, the crash handlers and the register `R8_GLOB_RESET_KEEP`.

## Build the firmware

- **MounRiver Studio:** open `CH591R-USB/CH591R-USB.wvproj` and build.
- **Command line:** with the RISC-V GCC12 of MounRiver Studio. The result is `CH591R-USB\obj\CH591R-USB.hex`.

```powershell
powershell -ExecutionPolicy Bypass -File CH591R-USB\build.ps1
```

## Command line

```bat
WCH-Programmer.exe --cli info
WCH-Programmer.exe --cli write firmware.hex
WCH-Programmer.exe --cli --port COM5 write firmware.bin
WCH-Programmer.exe --cli verify firmware.hex
WCH-Programmer.exe --cli --help
```

## Wiring a bare CH591R (TSSOP16)

| Pin | Name | USB | 3.3 V serial adapter |
|---|---|---|---|
| 5 | VIO33 | 3.3 V | 3.3 V |
| 15 | GND | GND | GND |
| 8 | PB11 / UD+ | D+ | - |
| 9 | PB10 / UD- | D- | - |
| 6 | PA8 / RXD1 | - | adapter TX |
| 7 | PA9 / TXD1 | - | adapter RX |
| 11 | PB22 / BOOT | GND at power-up | GND at power-up |

> [!WARNING]
> The chip runs on **3.3 V**. Do not connect the 5 V of USB directly to it.

## Questions

**When is the BOOT button needed again?**
After loading a program without `usb_boot.c`; if a program switches interrupts or USB off for good, stops before `usb_boot_init()` or overwrites its own memory; and to change the chip configuration.

**What if my program hangs or crashes?**
A program stuck in a loop can be replaced without the button. A crash ends in the bootloader, ready for the next upload.

**Can I use a WCH-Link or ST-LINK?**
No. The CH591R has no debug pins, so it is programmed through its bootloader.

**The board is not found.**
Close any terminal that uses its serial port. With several boards connected, choose the COM port of the one you mean. Otherwise connect it once with BOOT held.

## Screenshots

| | |
|---|---|
| ![CH591R programmer for Windows, light theme](docs/ch591r-usb-programmer-light.png) | ![Editor for the CH591R data flash](docs/ch591r-data-flash-editor.png) |
| ![Comparing a firmware file with the CH591R flash](docs/ch591r-firmware-verify.png) | ![CH591R chip configuration](docs/ch591r-chip-configuration.png) |

## License

The Windows program is free to use; redistribution, modification and reverse engineering are not allowed. The firmware code may be used and changed in your own projects. See [LICENSE](LICENSE).

## Contact

You can reach me at [timahdizamani@gmail.com](mailto:timahdizamani@gmail.com).

Not made by or connected with Nanjing Qinheng Microelectronics (WCH) or STMicroelectronics.

---

<a id="persian"></a>

<div dir="rtl">

# پروگرامر USB میکروکنترلر CH591R — پروگرام بدون دکمهٔ BOOT

[English](#ch591r-usb-programmer--flash-the-wch-ch591r-over-usb-without-the-boot-button) | **فارسی**

نرم‌افزار ویندوز و کد نمونه برای پروگرام کردن میکروکنترلر RISC-V و بلوتوث **WCH CH591R** با کابل USB. فقط بار اول دکمهٔ BOOT را نگه می‌دارید. بعد از آن فایل `.hex` را انتخاب می‌کنید و **Start programming** را می‌زنید: بدون دکمه، بدون قطع و وصل و بدون پروگرامر جداگانه. هر بار پروگرام حدود یک ثانیه طول می‌کشد.

ساختهٔ **mahdi zamani**

[**دانلود WCH-Programmer.exe برای ویندوز**](../../releases/latest)

## امکانات

- **پروگرام از راه USB بدون دکمهٔ BOOT** برای برنامه‌هایی که ماژول کوچک `usb_boot` را دارند.
- **جایگزین سادهٔ WCHISPStudio** برای CH591R با چیدمانی شبیه STM32CubeProgrammer؛ با بوت‌لودر کارخانه‌ای تراشه (ISP) کار می‌کند.
- پروگرام فایل‌های `.hex`، `.bin`، `.elf` و `.s19` با verify و اجرا.
- **حالت خودکار** برای تولید: هر برد که وصل شود پروگرام و شمرده می‌شود.
- خواندن، ویرایش و نوشتن ۳۲ کیلوبایت data flash.
- اتصال با USB یا مبدل سریال ۳٫۳ ولت.
- تم روشن و تاریک، و خط فرمان.
- **کد نمونه**: چشمک‌زن LED از نوع WS2812 و پورت سریال USB (CDC) برای CH591R.

## محتوای ریپو

| مسیر | محتوا |
|---|---|
| [`WCH-Programmer.exe`](WCH-Programmer.exe) | نرم‌افزار ویندوز؛ یک فایل تکی، بدون نصب |
| [`CH591R-USB/`](CH591R-USB) | پروژهٔ کد C برای MounRiver Studio یا GCC |
| [`CH591R-USB/release/CH591R-USB.hex`](CH591R-USB/release/CH591R-USB.hex) | برنامهٔ چشمک‌زن، آمادهٔ پروگرام |

## شروع سریع: پروگرام کردن CH591R با USB

### ۱. نصب درایور

درایور **CH372 / CH375** را از سایت WCH نصب کنید. این درایور همراه WCHISPStudio هم نصب می‌شود.

### ۲. بار اول، با دکمهٔ BOOT

1. برد را از USB جدا کنید.
2. دکمهٔ **BOOT** را نگه دارید و کابل USB را وصل کنید.
3. نرم‌افزار `WCH-Programmer.exe` را باز کنید و پورت را روی **USB** بگذارید.
4. با **Browse...** فایل `CH591R-USB.hex` را انتخاب کنید.
5. در ستون راست، **Start programming** را بزنید.

### ۳. دفعه‌های بعد، بدون دکمه

فایل جدید را انتخاب کنید و **Start programming** را بزنید. نرم‌افزار خودش بوت‌لودر برد را روشن می‌کند، فایل را می‌ریزد و برنامه را اجرا می‌کند.

## نمونهٔ چشمک‌زن LED (WS2812)

LED رنگی برد CH591R قرمز چشمک می‌زند: ۵۰ میلی‌ثانیه روشن و ۴۵۰ میلی‌ثانیه خاموش. زمان‌ها و رنگ را در اول فایل [`main.c`](CH591R-USB/User/main.c) عوض کنید (`ON_MS`، `OFF_MS` و `red`).

> ⚠️ **مهم:** این LED به میکرو وصل نیست. پایهٔ **PA12** را با یک سیم یا جامپر به پایهٔ **DI** وصل کنید. اگر LED روی یک رنگ ثابت ماند، تماس سیم قطع شده است.

برد همزمان یک پورت سریال USB هم هست و `LED on` و `LED off` می‌فرستد.

## پروگرام بدون دکمه در پروژهٔ خودتان

فایل‌های `usb_boot.c` و `usb_boot.h` را از پوشهٔ [`CH591R-USB/User`](CH591R-USB/User) به پروژه اضافه کنید و `usb_boot_init()` را بلافاصله بعد از `SetSysClock()` صدا بزنید. نمونهٔ کد در [بخش انگلیسی](#add-button-free-usb-programming-to-your-own-ch591r-project) هست.

| تابع | کار |
|---|---|
| `usb_boot_init()` | USB را راه می‌اندازد و پروگرام بدون دکمه را فعال می‌کند |
| `usb_serial_print(text)` | فرستادن متن به کامپیوتر |
| `usb_serial_write(data, size)` | فرستادن داده؛ تعداد بایت پذیرفته‌شده را برمی‌گرداند |
| `usb_serial_read()` | یک بایت دریافتی، یا `-1` |
| `usb_serial_open()` | آیا پورت سریال در کامپیوتر باز است |
| `usb_boot_enter()` | رفتن به بوت‌لودر از داخل برنامه |

## ساختن کد

- **MounRiver Studio:** فایل `CH591R-USB/CH591R-USB.wvproj` را باز کنید و Build بزنید.
- **خط فرمان:** با کامپایلر RISC-V GCC12 که همراه MounRiver Studio است، اسکریپت `CH591R-USB\build.ps1` را اجرا کنید.

## پرسش‌ها

**کی دوباره دکمهٔ BOOT لازم می‌شود؟**
وقتی برنامه‌ای بدون `usb_boot.c` ریخته باشید؛ وقتی برنامه وقفه‌ها یا USB را برای همیشه ببندد، قبل از `usb_boot_init()` متوقف شود یا حافظهٔ خودش را خراب کند؛ و برای تغییر تنظیمات تراشه.

**اگر برنامه‌ام گیر کند یا کرش کند چه؟**
برنامه‌ای که در حلقه گیر کرده بدون دکمه عوض می‌شود. برنامه‌ای که کرش کند خودش وارد بوت‌لودر می‌شود.

**با WCH-Link یا ST-LINK هم می‌شود؟**
نه. CH591R پایهٔ دیباگ ندارد و فقط از راه بوت‌لودر پروگرام می‌شود.

**برد پیدا نمی‌شود.**
هر ترمینالی را که پورت سریال برد را باز کرده ببندید. اگر چند برد وصل است، پورت COM همان برد را انتخاب کنید. در غیر این صورت یک بار با دکمهٔ BOOT وصلش کنید.

> ⚠️ **هشدار:** تراشه با **۳٫۳ ولت** کار می‌کند. ۵ ولت USB را مستقیم به تراشهٔ تنها وصل نکنید.

## لایسنس

استفاده از نرم‌افزار ویندوز رایگان است؛ بازتوزیع، تغییر و مهندسی معکوس آن مجاز نیست. کد میکروکنترلر را می‌توانید در پروژه‌های خودتان استفاده کنید و تغییر دهید. متن کامل: [LICENSE](LICENSE).

## ارتباط با من

برای ارتباط با من می‌توانید از ایمیل [timahdizamani@gmail.com](mailto:timahdizamani@gmail.com) استفاده کنید.

</div>
