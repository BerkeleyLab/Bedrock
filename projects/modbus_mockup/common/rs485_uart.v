// Register map (base2 = 0x00): see uart_fifoPack.v

// Register map (base2 = 0x01):
// reg0: drive enable control bits
//   [0]: TX driver enable bit (M_DE) (R/W)
//   [1]: RX disable bit (M_RE_N) (R/W)
//   [2]: blank_rx bit (R/W). When this is high, the receiver is
//        disabled when transmitting to suppress the local echo (R/W)
// reg1:
//   [31:0] timeout_cycles (R/W)
//   RS485 TX drive_enable (M_DE) can be automatically reset after a
//   packet has been transmitted.
//   This happens when the UART is done, the FIFO is empty and
//   an additional `timeout_cycles` have expired.
//   When `timeout_cycles` is 0, auto-reset of M_DE is disabled.

module rs485_uart #(
    parameter BASE_ADDR=8'h00
)(
    // RS485 transceiver interface
	output          M_RE_N,
    output          M_TXD,
    input           M_RXD,
    output          M_DE,

    input  clk,
    input  rst,

    // Interrupt signals: Set when a byte is received.
    // Cleared when the byte is read from UART_RX_REG
    output            irq_rx_valid,
    // PicoRV32 packed MEM Bus interface
    input  [68:0]     mem_packed_fwd,
    output [32:0]     mem_packed_ret
);

wire [32:0] packed_sfr_ret, packed_URT_ret;
assign mem_packed_ret = packed_sfr_ret | packed_URT_ret;

// --------------------------------------------------------------
// SFR to control the drive enable (M_DE) pin from software
// --------------------------------------------------------------
wire [63:0] sfr_out;
wire [63:0] sfr_stb;
wire [31:0] timeout_cycles = sfr_out[63:32];

wire blank_rx;

reg de_reg = 0;
assign M_DE = de_reg;
wire de_stb = sfr_stb[0];
wire de_val = sfr_out[0];

assign {blank_rx, M_RE_N} = sfr_out[2:1];

sfr_pack #(
    .BASE_ADDR      (BASE_ADDR),
    .BASE2_ADDR     (8'h01),
    .N_REGS         (2)
) sfr_pack_inst (
    .clk            (clk),
    .rst            (rst),
    .mem_packed_fwd (mem_packed_fwd),
    .mem_packed_ret (packed_sfr_ret),
    .sfRegsOut      (sfr_out),
    .sfRegsIn       ({timeout_cycles, 29'h0, sfr_out[2:1], M_DE}),
    .sfRegsWrStr    (sfr_stb)
);


// --------------------------------------------------------------
//  just an ordinary UART
// --------------------------------------------------------------
// blank the RX line when we're transmitting, to avoid local echo
wire M_RXD_ = (blank_rx && M_DE) ? 1'b1 : M_RXD;

wire tx_busy;

uart_fifo_pack #(
    .DATA_WIDTH  (8),
    .BASE_ADDR   (BASE_ADDR),
    // Modbus is slow. For optimum performance, TX FIFO needs to be able
    // to hold 1 modbus-RTU packet (worst case 255 bytes)
    .AW_TX       (8),
    .AW_RX       (3)
) uart_inst1 (
    // Hardware interface
    .clk         (clk),
    .rst         (rst),
    .rxd         (M_RXD_),
    .txd         (M_TXD),
    .irq_rx_valid(irq_rx_valid),
    .tx_busy     (tx_busy),
    // PicoRV32 packed MEM Bus interface
    .mem_packed_fwd(mem_packed_fwd),
    .mem_packed_ret(packed_URT_ret)
);

reg [31:0] cnt = 0;

// Automatically clear the `drive_enable` bit `timeout_cycles` after the
// modbus packet was sent (fifo empty)
// Auto-clear is disabled when timeout_cycles == 0
always @(posedge clk) begin
    if (timeout_cycles > 0)
        if (cnt >= timeout_cycles) begin
            de_reg <= 0;
            cnt <= 0;
        end else begin
            if (de_reg && !tx_busy)
                cnt <= cnt + 1;
            else
                cnt <= 0;
        end
    else
        cnt <= 0;

    if (de_stb)
        de_reg <= de_val;
end

endmodule
