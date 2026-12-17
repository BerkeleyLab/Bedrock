// what we got here:
//   * picorv CPU core with some memory, UART and GPIO
//   * CPU to localbus bridge
//   * a localbus address decoder + some random peripherals
//   * 256 words of memory, 3 x LED PWM, 2 x button state, 64 bit clock cycle count, XADC core
//   * all of these can be accessed over modbus

`timescale 1 ns / 1 ps

// tell newadd.py to place the address decoding logic here
// `define LB_DECODE_system

// import the newadd.py generated macros
// `include "system_auto.vh"

// --------------------------------------------------------------
//  Interface to the outside world (which is fpga pins or testbench)
// --------------------------------------------------------------
module system #(
    parameter SYSTEM_HEX_PATH="system32.hex"
) (
    input               clk,
    input               cpu_reset,

    // GPIO
    inout  [31:0]       gpio_z,

    // UART
    output              uart_tx0,  // debug
    input               uart_rx0,

    // output              uart_tx1,  // modbus
    // input               uart_rx1,

    // RS485
    output              M_RE_N,
    output              M_TXD,
    input               M_RXD,
    output              M_DE,

    output              trap,

    // Peripherals for Modbus demo
    // LEDs
    output reg [1:0]    leds,
    output              led_r,
    output              led_g,
    output              led_b,

    input [1:0]         btns,

    input [1:0]         xa_p,
    input [1:0]         xa_n
);

// --------------------------------------------------------------
//  Interrupt mapping
// --------------------------------------------------------------
// Irq 0-15 = level triggered
localparam IRQ_TIMER0       = 8'h00;
localparam IRQ_EBREAK       = 8'h01;
localparam IRQ_BUSERR       = 8'h02;
// UART: IRQ when byte received. Cleared when byte read from UART_RX_REG
localparam IRQ_UART0_RX     = 8'h03;
localparam IRQ_UART1_RX     = 8'h04;

// --------------------------------------------------------------
//  Highest byte of the memory address selects peripherals
// --------------------------------------------------------------
// match settings.h
localparam BASE_MEM         = 8'h00;
localparam BASE_GPIO        = 8'h01;
localparam BASE_UART0       = 8'h02;
localparam BASE_UART1       = 8'h03;
localparam BASE_LOCALBUS    = 8'h04;

// --------------------------------------------------------------
//  Internal reset generator
// --------------------------------------------------------------
//  keep the cpu in reset for 0xFF cycles after the external reset was released
reg [7:0] cnt = 0;
wire [8:0] cnt_next = cnt+1;
always @(posedge clk) cnt <= (cpu_reset) ? 0 : cnt_next[8] ? 8'hff : cnt_next[7:0];
wire reset = ~cnt_next[8];

// --------------------------------------------------------------
//  Instantiate the packed picorv32 CPU core
// --------------------------------------------------------------
wire [31:0] irqFlags;
wire        mem_la_read;
wire        mem_la_write;
wire [31:0] mem_la_addr;
wire [31:0] mem_la_wdata;
wire [ 3:0] mem_la_wstrb;
wire [68:0] packed_cpu_fwd;
wire [32:0] packed_cpu_ret;

genvar g;
for(g=0; g<=31; g=g+1)
    pulldown(irqFlags[g]);

pico_pack cpu_inst (
    .clk           (clk),
    .reset         (reset),
    .trap          (trap),
    .irqFlags      (irqFlags), //Rising edge interrupts
    .mem_la_read   (mem_la_read), //Look ahead mem interface
    .mem_la_write  (mem_la_write),
    .mem_la_addr   (mem_la_addr),
    .mem_la_wdata  (mem_la_wdata),
    .mem_la_wstrb  (mem_la_wstrb),
    .mem_packed_fwd(packed_cpu_fwd), //CPU > PERIPHERAL
    .mem_packed_ret(packed_cpu_ret)  //CPU < PERIPHERAL
);

// --------------------------------------------------------------
//  32 bit Memory Bus
// --------------------------------------------------------------
wire [32:0] packed_mem_ret;
wire [32:0] packed_gpio_ret;
wire [32:0] packed_URT0_ret;
wire [32:0] packed_URT1_ret;
wire [32:0] packed_lb_ret;
assign packed_cpu_ret = packed_mem_ret |
                        packed_gpio_ret |
                        packed_URT0_ret |
                        packed_URT1_ret |
                        packed_lb_ret;

// --------------------------------------------------------------
//  Instantiate the memory (holds data and program!)
//  Active from mem_addr = 0 ... MEM_SIZE-1
// --------------------------------------------------------------
memory2_pack #(
    .MEM_INIT      (SYSTEM_HEX_PATH),
    .BASE_ADDR     (BASE_MEM)
) mem_inst (
    // Hardware interface
    .clk           (clk),
    .reset         (reset),
    // Look ahead interface
    .mem_la_read   (mem_la_read),
    .mem_la_write  (mem_la_write),
    .mem_la_addr   (mem_la_addr),
    .mem_la_wdata  (mem_la_wdata),
    .mem_la_wstrb  (mem_la_wstrb),
    // PicoRV32 packed MEM Bus interface
    .mem_packed_ret(packed_mem_ret)  //CPU < MEM
);

// --------------------------------------------------------------
//  GPIO module (used for testbench printing)
// --------------------------------------------------------------
gpioz_pack #(
    .BASE_ADDR   (BASE_GPIO)
) gpio (
    // Hardware interface
    .clk           (clk),
    .reset         (reset),
    // PicoRV32 packed MEM Bus interface
    .mem_packed_fwd(packed_cpu_fwd), //CPU > GPIO
    .mem_packed_ret(packed_gpio_ret), //CPU < GPIO
    // Hardware interface
    .gpio_z        (gpio_z)
);

// --------------------------------------------------------------
//  UART0, does printf
// --------------------------------------------------------------
uart_pack #(
    .DATA_WIDTH  (8),
    .BASE_ADDR   (BASE_UART0)
) uart_inst0 (
    // Hardware interface
    .clk         (clk),
    .rst         (reset),
    .rxd         (uart_rx0),
    .txd         (uart_tx0),
    .irq_rx_valid(irqFlags[IRQ_UART0_RX]),
    // PicoRV32 packed MEM Bus interface
    .mem_packed_fwd(packed_cpu_fwd), //CPU > URT
    .mem_packed_ret(packed_URT0_ret)  //CPU < URT
);

// --------------------------------------------------------------
//  UART1, does Modbus-RTU
// --------------------------------------------------------------
rs485_uart #(
    .BASE_ADDR   (BASE_UART1)
) uart_inst1 (
    // Hardware interface
    .clk         (clk),
    .rst         (reset),
    .M_RXD       (M_RXD),
    .M_TXD       (M_TXD),
    .M_RE_N      (M_RE_N),
    .M_DE        (M_DE),
    .irq_rx_valid(irqFlags[IRQ_UART1_RX]),

    // PicoRV32 packed MEM Bus interface
    .mem_packed_fwd(packed_cpu_fwd), //CPU > URT
    .mem_packed_ret(packed_URT1_ret)  //CPU < URT
);

// --------------------------------------------------------------
//  Make picorv drive the local-bus
// --------------------------------------------------------------
// localbus address map
// 0x00000 - 0x000FF is scratch-pad memory [R/W]
localparam LB_BTNS     = 20'h00100;  // 2 bit button state [R]
localparam LB_LEDS     = 20'h00101;  // 2 bit green leds (on / off) [W]
localparam LB_LED_R    = 20'h00102;  // 3 x 16 bit LED brightness [W]
localparam LB_LED_G    = 20'h00103;
localparam LB_LED_B    = 20'h00104;
localparam LB_CYCLES_L = 20'h00105;  // lower half of 64 bit cycle count, latches value [R]
localparam LB_CYCLES_H = 20'h00106;  // upper half of 64 bit cycle count [R]
localparam LB_XADC_AL  = 20'h00107;  // XADC alarm value [R]
// 0x00200 - 0x002FF is mapped to the XADC block [R]

localparam LB_ADW = 20;
localparam READ_DELAY = 3;

initial leds = 2'b00;
reg [15:0] pwm_r = 0;
reg [15:0] pwm_g = 0;
reg [15:0] pwm_b = 0;
reg [63:0] cycles = 0;   // count clock cycles
reg [63:0] cycles_ = 0;  // latched on read of LB_CYCLES_L

// high for READ_DELAY cycles?
wire lb_write;

// data must be stable on lb_rdata at the READ_DELAY cycle after lb_read goes high
wire lb_read;
reg lb_read_ = 1'b0;
wire [LB_ADW-1:0] lb_addr;
wire [31:0] lb_data;
reg [31:0] lb_rdata = 32'h12345678;
wire lb_clk = clk;

// TODO insert the newadd.py generated address decoder
// `AUTOMATIC_decode

lb_bridge #(
    .ADW(LB_ADW),
    .READ_DELAY(READ_DELAY),
    .BASE_ADDR(BASE_LOCALBUS)
) lb_bridge_inst (
    // PicoRV32 packed MEM Bus interface
    .lb_rvalid      (),
    .clk            (clk),
    .mem_packed_fwd (packed_cpu_fwd),
    .mem_packed_ret (packed_lb_ret),
    .busy           (1'b0),
    .lb_write       (lb_write),
    .lb_read        (lb_read),
    .lb_addr        (lb_addr),
    .lb_wdata       (lb_data),
    .lb_rdata       (lb_rdata)
);

// some memory which is attached to localbus and can be read and written
// by the picorv through lb_bridge
reg [31:0] lb_mem[255:0];
reg [31:0] lb_mem_r = 32'h0;

integer i;
initial
    for(i=0; i<=255; i=i+1)
        lb_mem[i] = i;

wire [15:0] xadc_data;
wire [8:0] xadc_alarm;

xadc_mon #() xadc_inst (
    .lb_clk     (clk),
    .reset      (reset),
    .lb_addr    (lb_addr[4:0]),
    .lb_data_out(xadc_data),
    .alarm_out  (xadc_alarm),
    .vp_in      (1'b0),
    .vn_in      (1'b0),
    .vaux_p     ({3'h0, xa_p[1], 7'h00, xa_p[0], 4'h0}),
    .vaux_n     ({3'h0, xa_n[1], 7'h00, xa_n[0], 4'h0})
);

// address decoder
always @(posedge clk) begin
    casex(lb_addr)
        20'h000xx:   lb_rdata <= lb_mem_r;
        LB_BTNS:     lb_rdata <= btns;
        LB_LED_R:    lb_rdata <= pwm_r;
        LB_LED_G:    lb_rdata <= pwm_g;
        LB_LED_B:    lb_rdata <= pwm_b;
        LB_CYCLES_L: lb_rdata <= cycles_[31:0];
        LB_CYCLES_H: lb_rdata <= cycles_[63:32];
        LB_XADC_AL:  lb_rdata <= xadc_alarm;
        20'h002xx:   lb_rdata <= xadc_data;
        default: lb_rdata <= 0;
    endcase

    if (lb_write) begin
        casex(lb_addr)
            20'h000xx:  lb_mem[lb_addr[7:0]] <= lb_data;
            LB_LEDS:    leds <= lb_data;
            LB_LED_R:   pwm_r <= lb_data;
            LB_LED_G:   pwm_g <= lb_data;
            LB_LED_B:   pwm_b <= lb_data;
        endcase
    end

    if (trap)
        leds <= 2'b11;

    lb_mem_r <= lb_mem[lb_addr[7:0]];
    lb_read_ <= lb_read;
    cycles <= cycles + 1;

    // 64 bit atomic read: latch value of cycles on read of LB_CYCLES_L
    if (!lb_read_ && lb_read && lb_addr == LB_CYCLES_L)
        cycles_ <= cycles;
end

// localbus_dummy lbd_inst // auto
// (
//     `AUTOMATIC_lbd_inst
// );

pwms #(
    .N(3)
) pwm_inst (
    .clk (clk),
    .vals({pwm_b, pwm_g, pwm_r}),
    .outs({led_b, led_g, led_r})
);
endmodule

// N x 16 bit PWM channels for the LEDs
module pwms #(
    parameter N = 1
) (
    input clk,
    input [N * 16 - 1: 0] vals,
    output reg [N - 1: 0] outs
);
    reg [15:0] cnt = 16'h0;
    integer i;
    always @(posedge clk) begin
        outs <= 32'hFFFFFFFF;
        for(i=0; i<N; i=i+1)
            if (cnt < vals[i * 16 +: 16])
                outs[i] <= 1'b0;  // enable LED
        cnt <= cnt + 1;
    end
endmodule
