XILINX_TOOL = VIVADO

include ../../../dir_list.mk
include $(BUILD_DIR)/top_rules.mk
include $(PICORV_DIR)/rules.mk

vpath %.c ../lib
vpath %.v ../common

SRC_V += $(TARGET).v picorv32.v uart_pack.v uart_rx.v uart_tx.v
SRC_V += mpack.v munpack.v pico_pack.v memory2_pack.v
SRC_V += stream_fifo.v shortfifo.v uart_fifo_pack.v uart_stream.v rs485_uart.v
SRC_V += fifo.v reg_tech_cdc.v
SRC_V += sfr_pack.v gpio_pack.v gpioz_pack.v xadc_mon.v dpram.v
SRC_V += pb_debouncer.v lb_reading.v lb_bridge.v

OBJS     += $(TARGET).o startup_irq.o print.o timer.o

#size of the blockRam [bytes]
BLOCK_RAM_SIZE = 6000

CFLAGS   += -I../lib -I../common
CFLAGS   += -DGIT_VERSION=\"$(GIT_VERSION)\"
CFLAGS   += -ffunction-sections
