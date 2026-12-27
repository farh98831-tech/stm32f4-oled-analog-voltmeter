# STM32F401RE OLED voltmeter

A NUCLEO-F401RE measures a potentiometer on A0 and displays voltage, percentage of full scale, the raw 12-bit ADC count and a bar graph on a 128 × 64 SSD1306 OLED. The firmware uses STM32 HAL, integer arithmetic and a 1 KiB framebuffer.

[Build the firmware](#build-the-firmware) · [Run the tests](#run-the-tests) · [Check the hardware](#check-the-hardware) · [GitHub Actions](https://github.com/farh98831-tech/stm32f4-oled-analog-voltmeter/actions/workflows/ci.yml)

## Wiring

Use a 10 kΩ linear potentiometer and a 3.3 V compatible I²C display with 7-bit address `0x3C`. Wire the board with power disconnected.

| Connect | NUCLEO-F401RE pin | Purpose |
| --- | --- | --- |
| OLED VDD and one outer potentiometer terminal | 3V3 | Supply |
| OLED GND and other outer terminal | GND | Common ground |
| Potentiometer wiper | A0 / PA0 | ADC1 channel 0 |
| OLED SCL or SCK | D15 / PB8 | I2C1 clock |
| OLED SDA | D14 / PB9 | I2C1 data |

**Input limits** — Keep A0 between ground and the board's ADC reference, nominally 3.3 V. This circuit has no input protection or isolation. Never connect 5 V, negative voltages or mains to A0. Check that the bus has pull-ups to 3.3 V. The firmware uses open-drain I²C at 400 kHz without internal pull-ups.

## Build the firmware

### Download a build

Open a successful [GitHub Actions run](https://github.com/farh98831-tech/stm32f4-oled-analog-voltmeter/actions/workflows/ci.yml) for the revision you want. Download the `voltmeter-f401re-3300mV` artifact and extract it. Each build includes the ELF, binary and link map for the 3.300 V setting. Artifacts are retained for 14 days. Only flash firmware from a revision you trust.

### GNU Make

From the repository root, use Git, GNU Make, a POSIX shell and Arm GNU Toolchain with newlib-nano. On Ubuntu, install `git make gcc-arm-none-eabi libnewlib-arm-none-eabi`.

```sh
make deps
make -j2 firmware
```

`make deps` fetches [STM32CubeF4 v1.28.3](https://github.com/STMicroelectronics/STM32CubeF4/tree/v1.28.3) into `.deps/`, checks the pinned revision and initializes the HAL and CMSIS device submodules. Subsequent builds can run offline. To use an existing package instead, run `make firmware CUBE_DIR=/path/to/STM32CubeF4`. Use a path without spaces. Local CubeMX-generated `Drivers/` take precedence over `.deps/` when present.

Open `build/firmware-3300/oled_project.elf` in STM32CubeProgrammer and program the NUCLEO-F401RE over its onboard ST-LINK. The same directory contains the raw binary and link map. Run `make clean` to remove build outputs before switching SDKs.

### STM32CubeIDE

1. Import the repository as an existing STM32CubeIDE project named `oled_project`.
2. Open `oled_project.ioc` and generate code with STM32Cube FW_F4 V1.28.3 to populate `Drivers/`. Keep user code sections enabled. Review the generated diff, especially the return-value check on `HAL_Init()` outside the user sections.
3. Build the Debug configuration and use the onboard ST-LINK to run the project. The IDE builds `Core/` and `Drivers/` only. Host test doubles belong exclusively to `tests/`.

## How to read the display

Each refresh starts a single conversion. The firmware waits up to 10 ms for completion and stops the ADC after each successful start. It rounds the voltage directly to 0.01 V and the percentage to the nearest whole percent.

| Raw ADC count | Voltage at 3.300 V reference | Percentage |
| ---: | ---: | ---: |
| 0 | 0.00 V | 0% |
| 300 | 0.24 V | 7% |
| 2016 | 1.62 V | 49% |
| 2048 | 1.65 V | 50% |
| 4092 | 3.30 V | 100% |
| 4095 | 3.30 V | 100% |

The endpoint scaling is `volts = raw × VREF / 4095`. Rounding can show 100% before the ADC reaches 4095. Use the raw count to distinguish those cases. The loop waits 50 ms after a normal refresh, in addition to conversion and transfer time.

**Reference adjustment** — Measure the board's ADC reference against ground with a trusted meter. For a measured 3.276 V, run `make firmware VREF_MV=3276` and use the ELF in `build/firmware-3276/`. In the IDE, define `VOLTMETER_VREF_MV=3276` in the compiler settings. This changes voltage scaling only. Noise, offset and gain errors still affect accuracy.

## Run the tests

A host C11 compiler and GNU Make are sufficient for both test commands. The sanitizer target needs AddressSanitizer and UndefinedBehaviorSanitizer support.

```sh
make test
make test VREF_MV=3276
make sanitize
```

The tests run the production conversion and display code against a simulated ADC and I²C bus. They check every 12-bit code, invalid readings, ADC start/poll/stop errors, graphics clipping and recovery after failed commands or page writes. GitHub Actions runs these checks and cross-compiles the firmware on pull requests and pushes to `main`. Bench testing is still required to establish accuracy and recovery on a particular board.

## Check the hardware

| Check | Expected behavior |
| --- | --- |
| Sweep the potentiometer slowly from end to end | The raw value and bar move together. Endpoints are near 0 and 4095. |
| Compare A0 with a trusted meter at several fixed positions | Record the reference voltage, raw count, displayed value and measured error. Investigate unexpected offsets or noisy connections. |
| Inspect an ADC failure in the debugger | The next successful OLED update replaces the reading and bar with `ADC ERROR` and `RETRYING...`. Normal readings resume after a valid conversion. |
| Test a missing OLED at startup | The firmware retries initialization after a 500 ms delay. Power down before restoring the wiring, then confirm normal startup. |

A failed OLED transfer can leave old or partial pixels visible until communication resumes. A persistent bus fault may require a power cycle. Treat a frozen display as invalid.

### Original prototype photos

[Low input](voltmeter_low.jpg) · [Midpoint](voltmeter_medium.jpg) · [High input](voltmeter_high.jpg)

These photos show an earlier firmware revision that truncated the readings. Near full scale the updated rounding can change the final digit.

## Project layout

| Path | Contents |
| --- | --- |
| [Core/Src/main.c](Core/Src/main.c) | Board initialization, refresh loop and retry interval |
| [Core/Src/voltmeter.c](Core/Src/voltmeter.c) | ADC acquisition, conversion, formatting and fault messages |
| [Core/Src/ssd1306.c](Core/Src/ssd1306.c) | SSD1306 initialization, drawing and I²C transfers |
| [Core/Inc](Core/Inc) · [Core/Startup](Core/Startup) | Headers, HAL configuration and startup assembly |
| [oled_project.ioc](oled_project.ioc) | CubeMX clock and pin settings |
| [tests](tests) · [makefile](makefile) | Host tests and build targets |

Pin assignments follow [ST UM1724, Table 16](https://www.st.com/resource/en/user_manual/dm00105823.pdf#page=44). See the [STM32F401xD/E datasheet](https://www.st.com/resource/en/datasheet/stm32f401re.pdf) for ADC electrical characteristics.
