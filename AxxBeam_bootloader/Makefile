# Self-contained Makefile for the AxxBeam bootloader.
#
# Reuses the application's HAL/CMSIS drivers, CMSIS startup and system file
# (../AxxBeam_firmware/...); adds only the bootloader's own main.c and linker.
#
#   make          # build build/AxxBeam_bootloader.elf/.bin/.hex, print size
#   make clean

TARGET      = AxxBeam_bootloader
BUILD_DIR   = build
OPT        ?= -Os

APP_DIR     = ../AxxBeam_firmware

PREFIX      = arm-none-eabi-
CC          = $(PREFIX)gcc
OBJCOPY     = $(PREFIX)objcopy
SIZE        = $(PREFIX)size

LDSCRIPT    = STM32G431KBUX_BL.ld

CPU         = -mcpu=cortex-m4
FPU         = -mfpu=fpv4-sp-d16
FLOAT_ABI   = -mfloat-abi=hard
MCU         = $(CPU) -mthumb $(FPU) $(FLOAT_ABI)

C_DEFS      = -DUSE_HAL_DRIVER -DSTM32G431xx

C_INCLUDES  = \
  -I. \
  -ICore/Inc \
  -I$(APP_DIR)/Core/Inc \
  -I$(APP_DIR)/Drivers/STM32G4xx_HAL_Driver/Inc \
  -I$(APP_DIR)/Drivers/STM32G4xx_HAL_Driver/Inc/Legacy \
  -I$(APP_DIR)/Drivers/CMSIS/Device/ST/STM32G4xx/Include \
  -I$(APP_DIR)/Drivers/CMSIS/Include

# Bootloader main + the application's system file + all HAL/LL drivers (unused
# modules self-exclude and are dropped by --gc-sections).
C_SOURCES   = Core/Src/bl_main.c \
  $(APP_DIR)/Core/Src/system_stm32g4xx.c \
  $(wildcard $(APP_DIR)/Drivers/STM32G4xx_HAL_Driver/Src/*.c)
ASM_SOURCES = $(APP_DIR)/Core/Startup/startup_stm32g431kbux.s

CFLAGS  = -MMD -MP $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) -Wall -fdata-sections -ffunction-sections \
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
