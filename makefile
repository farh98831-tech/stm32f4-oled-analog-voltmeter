# GNU Make, POSIX shell. The host tests have no STM32 toolchain dependencies.
.DEFAULT_GOAL := firmware
.DELETE_ON_ERROR:
.PHONY: firmware deps test sanitize clean

CROSS_COMPILE ?= arm-none-eabi-
ARM_CC := $(CROSS_COMPILE)gcc
CPU := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
LINKER := STM32F401RETX_FLASH.ld
VREF_MV ?= 3300
OUT := build/firmware-$(VREF_MV)
TARGET := $(OUT)/oled_project

# STM32CubeF4 v1.28.3 matches oled_project.ioc. Reuse CubeMX drivers if present.
CUBE_REV := 94cae6e83f00e276a11957e7833c01ac3d0bd7af
SDK := .deps/STM32CubeF4
CUBE_DIR ?= $(if $(wildcard Drivers/STM32F4xx_HAL_Driver/Inc/stm32f4xx_hal.h),.,$(SDK))
HAL := $(CUBE_DIR)/Drivers/STM32F4xx_HAL_Driver
CMSIS := $(CUBE_DIR)/Drivers/CMSIS

deps:
	@test -d $(SDK)/.git || git clone --filter=blob:none --sparse --depth 1 \
		--branch v1.28.3 https://github.com/STMicroelectronics/STM32CubeF4.git $(SDK)
	@test "$$(git -C $(SDK) rev-parse HEAD)" = "$(CUBE_REV)" || \
		{ echo "Unexpected STM32CubeF4 revision in $(SDK)"; exit 1; }
	git -C $(SDK) sparse-checkout set Drivers
	git -C $(SDK) submodule update --init --depth 1 -- \
		Drivers/CMSIS/Device/ST/STM32F4xx Drivers/STM32F4xx_HAL_Driver

APP := main voltmeter ssd1306 stm32f4xx_hal_msp stm32f4xx_it syscalls sysmem system_stm32f4xx
MODULES := hal hal_adc hal_adc_ex hal_cortex hal_dma hal_dma_ex hal_exti hal_flash \
           hal_flash_ex hal_flash_ramfunc hal_gpio hal_i2c hal_i2c_ex hal_pwr \
           hal_pwr_ex hal_rcc hal_rcc_ex
HAL_OBJECTS := $(addprefix $(OUT)/stm32f4xx_,$(addsuffix .o,$(MODULES)))
OBJECTS := $(addprefix $(OUT)/,$(addsuffix .o,$(APP))) $(HAL_OBJECTS) $(OUT)/startup.o
DEFINES := -DSTM32F401xE -DUSE_HAL_DRIVER -DVOLTMETER_VREF_MV=$(VREF_MV)
INCLUDES := -ICore/Inc -isystem $(HAL)/Inc -isystem $(HAL)/Inc/Legacy \
            -isystem $(CMSIS)/Include -isystem $(CMSIS)/Device/ST/STM32F4xx/Include
ARM_FLAGS := $(CPU) $(DEFINES) $(INCLUDES) -std=gnu11 -Os -g3 -Wall \
             -ffunction-sections -fdata-sections -MD -MP --specs=nano.specs

ifeq ($(wildcard $(HAL)/Inc/stm32f4xx_hal.h),)
firmware:
	@echo "Missing STM32 drivers. Run 'make deps' or set CUBE_DIR to your STM32CubeF4 root."
	@exit 1
else
firmware: $(TARGET).bin
	$(CROSS_COMPILE)size $(TARGET).elf
endif

$(OUT) build:
	mkdir -p $@

$(OUT)/%.o: Core/Src/%.c makefile | $(OUT)
	$(ARM_CC) $(ARM_FLAGS) -Wextra -Wformat=2 -Werror -c $< -o $@

$(HAL_OBJECTS): $(OUT)/%.o: $(HAL)/Src/%.c makefile | $(OUT)
	$(ARM_CC) $(ARM_FLAGS) -c $< -o $@

$(OUT)/startup.o: Core/Startup/startup_stm32f401retx.s makefile | $(OUT)
	$(ARM_CC) $(CPU) -c $< -o $@

$(TARGET).elf: $(OBJECTS) $(LINKER)
	$(ARM_CC) $(CPU) -T$(LINKER) -Wl,--gc-sections,-Map=$(TARGET).map \
		--specs=nano.specs --specs=nosys.specs $(OBJECTS) -o $@

$(TARGET).bin: $(TARGET).elf
	$(CROSS_COMPILE)objcopy -O binary $< $@

-include $(OBJECTS:.o=.d)

TEST_SRC := tests/test_voltmeter.c Core/Src/voltmeter.c Core/Src/ssd1306.c
TEST_DEPS := $(TEST_SRC) tests/fakes/stm32f4xx_hal.h Core/Inc/voltmeter.h Core/Inc/ssd1306.h makefile
TEST_FLAGS := -DVOLTMETER_VREF_MV=$(VREF_MV) -std=c11 -Itests/fakes -ICore/Inc -Wall -Wextra -Werror -Wformat=2 -Wpedantic

test: build/test_voltmeter-$(VREF_MV)
	./$<

sanitize: build/test_sanitize-$(VREF_MV)
	./$<

build/test_voltmeter-$(VREF_MV): $(TEST_DEPS) | build
	$(CC) $(TEST_FLAGS) -O2 $(TEST_SRC) -o $@

build/test_sanitize-$(VREF_MV): $(TEST_DEPS) | build
	$(CC) $(TEST_FLAGS) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
		-fno-omit-frame-pointer $(TEST_SRC) -o $@

clean:
	rm -rf build
