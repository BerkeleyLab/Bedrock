`timescale 1 ns / 1 ns

module system_top (
    input            sysclk,
    input [1:0]      btn,
    output [1:0]     led,

    output           led0_r,
    output           led0_g,
    output           led0_b,

    // debug uart
    output           uart_rxd_out,
    input            uart_txd_in,

    // modbus uart
    output           M_RE_N,
    output           M_TXD,
    input            M_RXD,
    output           M_DE,

    // 2 x analog input
    input [1:0]      xa_p,
    input [1:0]      xa_n
);

wire clk, locked;
xilinx7_clocks #(
    .DIFF_CLKIN     ("FALSE"),  // Single ended
    .CLKIN_PERIOD   (83.333),   // 12 MHz
    .MULT           (62.500),   // 750 MHz
    .DIV0           (7.500),    // 100 MHz
    .DIV1           (7.500)     // 100 MHz
) clk_inst(
    .sysclk_p (sysclk),
    .sysclk_n (1'b0),
    .sysclk_buf(sysclk_buf),
    .reset    (1'b0),
    .clk_out0 (clk),
    .clk_out1 (),
    .locked   (locked)
);

wire [31:0] gpio_z;

system #(
    .SYSTEM_HEX_PATH("system32.dat")
) system_inst (
    .clk        (clk),
    .cpu_reset  (~locked),
    .trap       (),

    .uart_tx0   (uart_rxd_out),
    .uart_rx0   (uart_txd_in),

    .M_RE_N     (M_RE_N),
    .M_TXD      (M_TXD),
    .M_RXD      (M_RXD),
    .M_DE       (M_DE),

    .gpio_z     (gpio_z),
    .btns       (btn),
    .leds       (led),
    .led_r      (led0_r),
    .led_g      (led0_g),
    .led_b      (led0_b),

    // 2 x analog input
    .xa_p       (xa_p),
    .xa_n       (xa_n)
);
endmodule
