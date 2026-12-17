TARGET = system

include ../common/common.mk

BOOTLOADER_SERIAL = /dev/ttyUSB1
BOOTLOADER_BAUDRATE = 921600

SRC_V += system.v xilinx7_clocks.v $(TARGET)_top.v
OBJS += mb_client.o mb_reg_map.o bootloader.o
CFLAGS += -DBOOTLOADER_BAUDRATE=$(BOOTLOADER_BAUDRATE)

SYNTH_OPT = -DBLOCK_RAM_SIZE=$(BLOCK_RAM_SIZE)
HARDWARE = cmod_a7

all: $(TARGET)_top.bit

$(TARGET).elf: $(OBJS) 0x0e0.lds

$(TARGET)_top.bit: $(SRC_V) $(TARGET)32.dat

CLEAN += $(TARGET)_top.bit
CLEAN_DIRS += .ipynb_checkpoints _xilinx .Xil

include $(BUILD_DIR)/bottom_rules.mk
