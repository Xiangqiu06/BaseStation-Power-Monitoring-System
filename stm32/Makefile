# make NODE=1 或 make ROLE=gateway
# 工具链目录加入 PATH 后可直接构建，也可通过 TOOLCHAIN 指定目录。
TOOLCHAIN ?=
PREFIX    := $(if $(TOOLCHAIN),$(TOOLCHAIN)/)arm-none-eabi-
CC        := $(PREFIX)gcc
AS        := $(CC)
OBJCOPY   := $(PREFIX)objcopy
SIZE      := $(PREFIX)size

ROLE ?= node
NODE ?= 1

ifeq ($(ROLE),gateway)
  ROLE_DEF := -DAPP_ROLE=ROLE_GATEWAY
  TARGET   := gateway
else
  ROLE_DEF := -DAPP_ROLE=ROLE_NODE
  TARGET   := node
endif

BUILD := build/$(TARGET)-$(NODE)

C_SRCS := \
  Core/main.c \
  Core/system_clock.c \
  BSP/bsp_uart.c \
  BSP/bsp_adc.c \
  BSP/bsp_ds18b20.c \
  BSP/bsp_sx1278.c \
  BSP/bsp_modbus_slave.c \
  App/app_state.c \
  App/soc.c \
  App/bat_task.c \
  App/lora_task.c

ASM_SRCS := Core/startup_stm32f103xe_gcc.s

RTOS_SRCS := \
  Middlewares/FreeRTOS/tasks.c \
  Middlewares/FreeRTOS/list.c \
  Middlewares/FreeRTOS/queue.c \
  Middlewares/FreeRTOS/timers.c \
  Middlewares/FreeRTOS/portable/GCC/ARM_CM3/port.c \
  Middlewares/FreeRTOS/portable/MemMang/heap_4.c

MCU     := -mcpu=cortex-m3 -mthumb
DEFS    := -DSTM32F103xE -DUSE_FULL_LL_DRIVER $(ROLE_DEF) -DNODE_ID=$(NODE)
INCS    := -ICore -IBSP -IApp \
           -IDrivers/CMSIS/Include \
           -IDrivers/CMSIS/Device/ST/STM32F1xx/Include \
           -IMiddlewares/FreeRTOS/include \
           -IMiddlewares/FreeRTOS/portable/GCC/ARM_CM3

CFLAGS  := $(MCU) $(DEFS) $(INCS) -O2 -g3 -Wall -Wextra \
           -ffunction-sections -fdata-sections -fno-common \
           -std=gnu11

LDFLAGS := $(MCU) -TSTM32F103RCTx_FLASH.ld \
           -specs=nosys.specs -Wl,--gc-sections \
           -Wl,-Map=$(BUILD)/$(TARGET).map -lm

OBJS := $(addprefix $(BUILD)/,$(notdir $(C_SRCS:.c=.o)))
OBJS += $(addprefix $(BUILD)/,$(notdir $(ASM_SRCS:.s=.o)))
OBJS += $(addprefix $(BUILD)/,$(notdir $(RTOS_SRCS:.c=.o)))

vpath %.c Core BSP App Middlewares/FreeRTOS Middlewares/FreeRTOS/portable/GCC/ARM_CM3 Middlewares/FreeRTOS/portable/MemMang
vpath %.s Core

.PHONY: all clean flash size

all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).bin size

$(BUILD):
ifeq ($(OS),Windows_NT)
	@if not exist "$(subst /,\,$@)" mkdir "$(subst /,\,$@)"
else
	@mkdir -p $@
endif

$(BUILD)/%.o: %.c Makefile | $(BUILD)
	@echo "CC  $<"
	@$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: %.s Makefile | $(BUILD)
	@echo "AS  $<"
	@$(AS) $(MCU) -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) STM32F103RCTx_FLASH.ld
	@echo "LD  $@"
	@$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	@$(OBJCOPY) -O ihex $< $@

$(BUILD)/$(TARGET).bin: $(BUILD)/$(TARGET).elf
	@$(OBJCOPY) -O binary $< $@

size: $(BUILD)/$(TARGET).elf
	@$(SIZE) $(BUILD)/$(TARGET).elf

flash: $(BUILD)/$(TARGET).bin
	st-flash write $(BUILD)/$(TARGET).bin 0x8000000

-include $(OBJS:.o=.d)

clean:
ifeq ($(OS),Windows_NT)
	@if exist build rmdir /s /q build
else
	rm -rf build
endif
