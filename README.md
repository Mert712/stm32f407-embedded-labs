# STM32F407VG Embedded Systems Labs

A progressive suite of six embedded C laboratory projects built for the **STM32F407VG Discovery** (ARM Cortex-M4, 168 MHz) using **STM32CubeIDE** and the STM32 HAL. Each lab builds incrementally on the previous one, integrating I2C displays, ultrasonic ranging, SPI motion sensing, single-wire environmental monitoring, an interactive RTC alarm clock, and hardware PWM servo control.

![MCU](https://img.shields.io/badge/MCU-STM32F407VGT6-blue)
![Core](https://img.shields.io/badge/Core-ARM%20Cortex--M4-green)
![Toolchain](https://img.shields.io/badge/Toolchain-STM32CubeIDE-orange)
![Language](https://img.shields.io/badge/Language-Embedded%20C-lightgrey)

---

## Lab Progression

| Folder | Lab | Peripherals Used | Summary |
|---|---|---|---|
| [`01-oled-display/`](01-oled-display) | OLED Display Driver | `I2C1`, `SPI1` | Initializes a 128×64 SSD1306 OLED screen over Fast-Mode I2C (400 kHz) and renders text/graphics primitives via `OledLib`. |
| [`02-ultrasonic-distance/`](02-ultrasonic-distance) | Ultrasonic Distance | `TIM4 CH1` (PWM), `TIM2 CH1/CH2` (IC), `TIM7` | Drives an HC-SR04 trigger pulse on `TIM4`, measures echo pulse width in hardware using `TIM2` slave reset Input Capture, and updates live distance on OLED. |
| [`03-accelerometer-lis3dsh/`](03-accelerometer-lis3dsh) | Accelerometer (LIS3DSH) | `SPI1`, `EXTI0` (`PE0`) | Configures the onboard LIS3DSH MEMS accelerometer via SPI with FIFO/interrupt readout and displays real-time X/Y/Z acceleration alongside distance. |
| [`04-dht22-humidity-temp/`](04-dht22-humidity-temp) | Humidity & Temperature | `PB9` (1-Wire GPIO), `TIM1` (µs timer) | Implements DHT22 timing-accurate bit-banged protocol using `TIM1` at 1 MHz and plots real-time temperature/humidity history graphs on the OLED. |
| [`05-rtc-alarm-clock/`](05-rtc-alarm-clock) | RTC Alarm Clock | `RTC` (LSI), `PA0` (`USER_BTN`), `RTC_Alarm_IRQn` | Adds an analog + digital clock UI with Alarm A interrupt support. Uses the onboard blue button (`ButtonLib`) for single/double/long press editing of time, date, and alarm. |
| [`06-servo-pwm-control/`](06-servo-pwm-control) | Servo PWM Control | `TIM3 CH1` (`PB4`, 50 Hz PWM) | Integrates SG90 servo motor control into the multi-sensor firmware, sweeping between `-90°` and `+90°` via compare register updates (`CCR1` 50–100). |

### Shared Libraries (`shared-libs/`)

- **`OledLib/`** — SSD1306 128×64 framebuffer, text rendering, and 2D drawing primitives (`IO_SSD1306`, `IO_Graphics`).
- **`ButtonLib/`** — Debounced push-button state machine supporting short press, double press, long press, and auto-repeat.
- **`RingBuffer/`** — Lock-friendly ring buffer utility for UART/DMA streams.
- **`TimeLib/`** — Time formatting helpers and DS3231 RTC interface definitions.

---

## Hardware Pinout & Peripheral Map (Final Lab — `Lab6Servo.ioc`)

System clock is configured at **168 MHz** from the 8 MHz HSE crystal via PLL (`APB1` timers: 84 MHz, `APB2` timers: 168 MHz).

| Component / Function | Peripheral | Pin(s) | Key Configuration |
|---|---|---|---|
| SSD1306 128×64 OLED | `I2C1` | `PB7` (SDA), `PB8` (SCL) | Fast Mode (400 kHz) |
| HC-SR04 Ultrasonic Trigger | `TIM4 CH1` | `PB6` | PWM Output (`PSC=419`, `ARR=49999`, `Pulse=2`) |
| HC-SR04 Ultrasonic Echo | `TIM2 CH1/CH2` | `PA15` | Input Capture, Slave Reset Mode (`PSC=83`, 1 MHz tick) |
| LIS3DSH Accelerometer | `SPI1` | `PA5` (SCK), `PA6` (MISO), `PA7` (MOSI), `PE3` (CS), `PE0` (`EXTI0`) | Full-Duplex Master, 328.125 kbit/s |
| DHT22 Temp/Humidity | GPIO + `TIM1` | `PB9` (Data) | `TIM1` 1 MHz µs delay timer (`PSC=167`, `ARR=65535`) |
| SG90 Servo Motor | `TIM3 CH1` | `PB4` | 50 Hz PWM (`PSC=1679`, `ARR=999`, `CCR1`: 50–100) |
| Display Refresh Tick | `TIM7` | Internal | Periodic base timer (`PSC=8399`, `ARR=999`, 10 Hz) |
| Real-Time Clock & Alarm | `RTC` | Internal (`LSI` 32 kHz) | `AsynchPrediv=127`, `SynchPrediv=255`, Alarm A IRQ |
| Blue User Button *(Lab 5)* | GPIO Input | `PA0` (`USER_BTN`) | Single, double, long press & repeat editing |
| Onboard Status LEDs | GPIO Output | `PD12` (G), `PD13` (O), `PD14` (R), `PD15` (B) | Active-high indicators |

---

## Repository Structure

```text
stm32f407-embedded-labs/
├── 01-oled-display/
├── 02-ultrasonic-distance/
├── 03-accelerometer-lis3dsh/
├── 04-dht22-humidity-temp/
├── 05-rtc-alarm-clock/
├── 06-servo-pwm-control/
├── shared-libs/
│   ├── ButtonLib/
│   ├── OledLib/
│   ├── RingBuffer/
│   └── TimeLib/
├── .gitignore
└── README.md
```

> **Note:** Auto-generated STM32Cube HAL `Drivers/` and compiled `Debug/` outputs are intentionally omitted to keep the repository lightweight.

---

## How to Build & Run

1. Open **STM32CubeIDE** (configured with `STM32Cube FW_F4 V1.28.1` or compatible).
2. Create or import the lab directory and open its `*.ioc` file inside STM32CubeMX (integrated in STM32CubeIDE).
3. Click **Generate Code** (`Alt+K`) to regenerate the vendor `Drivers/` folder while keeping `Core/Src` and `Core/Inc` intact.
4. Add the relevant folders from `shared-libs/` (e.g., `OledLib`, `ButtonLib`) to your project include paths and source build list.
5. Build (`Ctrl+B`) and flash to an **STM32F407VG Discovery** board via ST-Link.

---

## Author

- **Esat Mert Sayıcı** — [@Mert712](https://github.com/Mert712)
