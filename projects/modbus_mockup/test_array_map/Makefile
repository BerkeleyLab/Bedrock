# Try some of these:
# make clean system.vcd
# make clean system_view
TARGET = system

include ../common/common.mk

OBJS += mb_client.o mb_array_map.o
SRC_V += system_tb.v
CFLAGS += -DSIMULATION
VFLAGS += -DSIMULATE

all: $(TARGET).vcd
$(TARGET).elf: $(OBJS) 0x000.lds
$(TARGET)_tb: $(SRC_V)
$(TARGET).vcd: $(TARGET)32.hex
.PRECIOUS: $(TARGET).vcd

include $(BUILD_DIR)/bottom_rules.mk
