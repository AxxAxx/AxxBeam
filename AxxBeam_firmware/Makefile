# Self-contained Makefile for the AxxBeam application firmware.
#
# Used by CI (.github/workflows) and for local command-line builds. STM32CubeIDE
# generates its own per-config makefiles under Debug/, but those are -O0 debug
# builds tied to the IDE; this one produces the size-optimized release image that
# ships in GitHub releases and is delivered to the lamp over OTA.
#
#   make            # build build/AxxBeam.elf/.bin/.hex, print size
#   make clean
#   FW_VERSION=v4.3 make   # stamp the release name (informational)

TARGET      = AxxBeam
BUILD_DIR   = build
OPT        ?= -Os

PREFIX      = arm-none-eabi-
CC          = $(PREFIX)gcc
OBJCOPY     = $(PREFIX)objcopy
SIZE        = $(PREFIX)size

LDSCRIPT    = STM32G431KBUX_FLASH.ld

# MCU / FPU
CPU         = -mcpu=cortex-m4
FPU         = -mfpu=fpv4-sp-d16
FLOAT_ABI   = -mfloat-abi=hard
MCU         = $(CPU) -mthumb $(FPU) $(FLOAT_ABI)

C_DEFS      = -DUSE_HAL_DRIVER -DSTM32G431xx

C_INCLUDES  = \
  -ICore/Inc \
  -IDrivers/STM32G4xx_HAL_Driver/Inc \
  -IDrivers/STM32G4xx_HAL_Driver/Inc/Legacy \
  -IDrivers/CMSIS/Device/ST/STM32G4xx/Include \
  -IDrivers/CMSIS/Include

# Sources: every application/Core source, every HAL/LL driver (unused modules
# self-exclude via their HAL_*_MODULE_ENABLED guards and are dropped by
# --gc-sections), and the CMSIS startup.
C_SOURCES   = $(wildcard Core/Src/*.c) $(wildcard Drivers/STM32G4xx_HAL_Driver/Src/*.c)
ASM_SOURCES = Core/Startup/startup_stm32g431kbux.s

CFLAGS  = -MMD -MP $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) -Wall -Wdouble-promotion -fdata-sections -ffunction-sections \
          -std=gnu11 --specs=nano.specs
LDFLAGS = $(MCU) --specs=nano.specs --specs=nosys.specs -T$(LDSCRIPT) \
          -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref -Wl,--gc-sections -static \
          -Wl,--start-group -lc -lm -Wl,--end-group

OBJECTS  = $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(C_SOURCES)))
OBJECTS += $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))

all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).bin $(BUILD_DIR)/$(TARGET).hex size

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) -c $(CFLAGS) $< -o $@

$(BUILD_DIR)/%.o: %.s | $(BUILD_DIR)
	$(CC) -c $(MCU) $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary -S $< $@

$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O ihex $< $@

size: $(BUILD_DIR)/$(TARGET).elf
	$(SIZE) $<

$(BUILD_DIR):
	mkdir $(BUILD_DIR)

# rebuild when a header changes
-include $(wildcard $(BUILD_DIR)/*.d)

clean:
	rm -rf $(BUILD_DIR)

.PHONY: all clean size
