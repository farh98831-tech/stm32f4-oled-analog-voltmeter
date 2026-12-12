# STM32F401RE Real-Time OLED Analog Voltmeter

A real-time embedded voltmeter built on the **STM32F401RE Nucleo-64 (MB1136)** microcontroller using **Embedded C** and **STM32 HAL**. The firmware samples an analog input voltage via the 12-bit ADC peripheral and renders the live voltage, percentage scale, raw ADC count, and a dynamic progress bar on a **0.96" SSD1306 I2C OLED display**.

---

## Features

- **12-Bit ADC Sampling:** Reads analog voltage from `0.00 V` to `3.30 V` (`0` to `4095` raw counts) using `ADC1`.
- **I2C OLED Telemetry:** Drives a 128x64 SSD1306 display over `I2C1` (`400 kHz` Fast Mode).
- **Live Visual Feedback:** Displays calculated voltage (`V`), normalized percentage (`%`), raw ADC integer value, and a real-time graphical progress bar.

---

## Hardware Components

| Component | Specification |
| :--- | :--- |
| **Microcontroller Board** | STMicroelectronics Nucleo-F401RE (`MB1136 Rev C`, ARM Cortex-M4) |
| **Display** | 0.96" 128x64 Monochrome OLED (SSD1306 Driver, I2C Interface) |
| **Input Sensor** | 10kΩ Rotary Potentiometer (configured as a 3.3V voltage divider) |
| **Prototyping** | MB-102 Solderless Breadboard & Male-to-Male / Male-to-Female Jumper Wires |

---

## Pinout & Wiring

### 1. SSD1306 OLED Display (`I2C1`)
| OLED Pin | STM32 Nucleo Pin | Function |
| :--- | :--- | :--- |
| `GND` | `GND` | Common Ground |
| `VDD` | `3V3` | 3.3V Power Supply |
| `SCK` | `PB8` (`SCL / D15`) | I2C1 Serial Clock |
| `SDA` | `PB9` (`SDA / D14`) | I2C1 Serial Data |

### 2. Potentiometer (`ADC1`)
| Potentiometer Pin | STM32 Nucleo Pin | Function |
| :--- | :--- | :--- |
| Pin 1 (Left) | `3V3` | Reference High (`3.3V`) |
| Pin 2 (Middle / Wiper) | `PA0` (`A0`) | Analog Input (`ADC1_IN0`) |
| Pin 3 (Right) | `GND` | Reference Low (`0V`) |

---

## How It Works

1. **Initialization:** `HAL_Init()`, system clocks, `MX_GPIO_Init()`, `MX_I2C1_Init()`, and `MX_ADC1_Init()` configure the peripherals, followed by `ssd1306_Init()` to clear and initialize the OLED buffer.
2. **ADC Conversion:** In the main control loop, `HAL_ADC_Start()` and `HAL_ADC_PollForConversion()` capture a 12-bit unsigned integer (`0–4095`).
3. **Signal Scaling:**
   $$\text{Voltage (V)} = \left(\frac{\text{Raw ADC}}{4095}\right) \times 3.3$$
   $$\text{Percentage (\%)} = \left(\frac{\text{Raw ADC}}{4095}\right) \times 100$$
4. **Display Rendering:** Formatted strings (`sprintf`) and filled rectangle primitives update the SSD1306 frame buffer and push the frame to the screen via `ssd1306_UpdateScreen()`.

---
## Hardware Verification

Full-range linear voltage sweep tested from `0 V` to `3.3 V` across the 12-bit ADC scale (`0–4095`):

| Low Scale (`0.24 V` / `7%`) | Midpoint (`1.62 V` / `49%`) | Full Scale (`3.29 V` / `99%`) |
| :---: | :---: | :---: |
| ![Low Voltage Reading](voltmeter_low.jpg) | ![Midpoint Voltage Reading](voltmeter_medium.jpg) | ![Full Scale Voltage Reading](voltmeter_high.jpg) |
| `RAW ADC: 300 / 4095` | `RAW ADC: 2016 / 4095` | `RAW ADC: 4092 / 4095` |
## Project Structure
## Project Structure

```text
├── main.c                      # Main application loop, ADC polling, and OLED UI logic
├── main.h                      # Pin definitions and global peripheral declarations
├── ssd1306.c                   # SSD1306 I2C OLED driver implementation
├── ssd1306.h                   # SSD1306 driver header and display primitives
├── stm32f4xx_hal_msp.c         # Low-level MCU peripheral initialization (ADC1, I2C1, GPIO)
├── stm32f4xx_hal_conf.h        # STM32F4xx HAL module configuration
├── stm32f4xx_it.c              # Cortex-M4 system and peripheral interrupt handlers
├── stm32f4xx_it.h              # Interrupt handler prototypes
├── system_stm32f4xx.c          # CMSIS system clock configuration
├── startup_stm32f401retx.s     # Vector table and reset startup assembly code
├── syscalls.c                  # Minimal newlib system call stubs
├── sysmem.c                    # Heap memory management (_sbrk)
├── STM32F401RETX_FLASH.ld      # Flash memory linker script
├── STM32F401RETX_RAM.ld        # RAM linker script
├── oled_project.ioc            # STM32CubeMX hardware pinout & clock configuration
├── voltmeter_low.jpg           # Hardware verification photo (0.24 V)
├── voltmeter_medium.jpg        # Hardware verification photo (1.62 V)
└── voltmeter_high.jpg          # Hardware verification photo (3.29 V)
