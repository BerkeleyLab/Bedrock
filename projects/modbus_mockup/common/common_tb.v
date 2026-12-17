//this file only works when included as part of another file!

    // parameters need to match settings.h

    // Simulated clock rate in [Hz]
    localparam F_CLK = 100000000;

    // Simulated clock period in [ns]
    localparam CLK_PERIOD_NS = 1000000000 / F_CLK;

    // match settings.h
    localparam BAUD_RATE1 = 1000000;

    // UART clock dividers (they have an additional /8 divider inside)
    localparam UART1_CLK_DIV = F_CLK / BAUD_RATE1 / 8;

    reg clk_p=1, clk_n=0;
    always #(CLK_PERIOD_NS / 2) begin
        clk_p = ~clk_p;
        clk_n = ~clk_n;
    end

    // ------------------------------------------------------------------------
    //  Handle the power on Reset
    // ------------------------------------------------------------------------
    reg reset = 1;
    reg pass = 1;
    initial begin
        if ($test$plusargs("vcd")) begin
            $dumpfile("system.vcd");
            $dumpvars(7, general_tb);
        end
        $display("UART1 baud_rate: %8d (clk_div: %4d)", BAUD_RATE1, UART1_CLK_DIV);
        repeat(100) @(posedge clk_p);
        reset <= 0;

        repeat(400000) @(posedge clk_p);  // 4 ms
        $display("TIMEOUT");
        $display("FAIL");
        $stop();
    end

    // ------------------------------------------------------------------------
    //  Instantiate the unit under test (system.v)
    // ------------------------------------------------------------------------
    wire trap;
    wire M_TXD, M_DE, M_RXD_;
    wire M_RXD = M_DE ? M_TXD : M_RXD_;  // simulate local echo on transmit
    wire [31:0]gpio_z;
    `define DEBUGREGS

    system #(
        .SYSTEM_HEX_PATH("./system32.hex")
    ) uut (
        .clk        (clk_p),
        .cpu_reset  (reset),

        .uart_tx0   (),
        .uart_rx0   (1'b1),

        .M_RE_N     (),
        .M_TXD      (M_TXD),
        .M_RXD      (M_RXD),
        .M_DE       (M_DE),

        .gpio_z     (gpio_z),
        .btns       (2'b00),
        .trap       (trap),

        // 2 x analog input
        .xa_p       (2'h0),
        .xa_n       (2'h0)
    );

    assign gpio_z[31:0] = 0;

    // (ab)use GPIO module to allow printf to terminal
    always @(posedge clk_p)
        if(|uut.gpio.gpioInst.sfrInst.sfRegsWrStr[7:0])
            $write("%c", uut.gpio.gpioInst.sfrInst.sfRegsOut[7:0]);

    //-----------------------------------------
    // fake Modbus-RTU PLC
    //-----------------------------------------
    reg [7:0] utx_tdata = 8'h0;
    reg        utx_tvalid = 1'b0;
    wire       utx_tready;
    uart_tx #(
        .DATA_WIDTH(8)
    ) uart_tx_inst (
        .prescale         (UART1_CLK_DIV[15:0]),
        .clk              (clk_p),
        .rst              (reset),
        .input_axis_tdata (utx_tdata),
        .input_axis_tvalid(utx_tvalid),
        .output_axis_tready(utx_tready),
        .txd              (M_RXD_)
    );

    wire [7:0] urx_tdata;
    wire       urx_tvalid;
    reg        urx_tready = 0;
    uart_rx #(
        .DATA_WIDTH(8)
    ) uart_rx_inst (
        .prescale         (UART1_CLK_DIV[15:0]),
        .clk              (clk_p),
        .rst              (reset),
        .output_axis_tdata (urx_tdata),
        .output_axis_tvalid(urx_tvalid),
        .input_axis_tready (1'b1),
        .rxd               (M_TXD)
    );

    // one character of delay
    task cd;
        repeat (UART1_CLK_DIV * 8 * 10) @(posedge clk_p);
    endtask

    // write a character to the modbus UART
    task wc;
        input [7:0] char;
        begin
            wait(utx_tready);
            @ (posedge clk_p);
            utx_tdata = char;
            utx_tvalid = 1'b1;
            @ (posedge clk_p);
            utx_tvalid = 1'b0;
        end
    endtask

    // write characters to the modbus UART (verilog sucks!)
    task wcs;
        input [1023:0] chars;
        input [7:0] nChars;
        integer i;
        begin
            for (i=nChars - 1; i>=0; i=i - 1)
                wc(chars[8 * i +: 8]);
        end
    endtask

    // expect a character from the modbus UART
    task ec;
        input [7:0] char;
        begin
            wait (urx_tvalid && !urx_tready);
            @ (posedge clk_p);
            if (urx_tdata !== char) begin
                $write("<%2x != %2x> ", urx_tdata, char);
                pass = 0;
            end
            urx_tready <= 1;
            @ (posedge clk_p);
            urx_tready <= 0;
        end
    endtask

    // expect characters from the modbus UART
    task ecs;
        input [1023:0] chars;
        input [7:0] nChars;
        integer i;
        begin
            for (i=nChars-1; i>=0; i=i - 1)
                ec(chars[8 * i +: 8]);
            // There must be >= 3.5 chars of silence after the packet
            repeat(4) cd();
        end
    endtask

    // `retVal` is the value returned from main()
    wire [31:0] retVal = uut.cpu_inst.picorv32_core.dbg_reg_x10;
    always @(posedge clk_p) begin
        // CPU shouldn't trap in this simulation
        if (~reset && trap) begin
            $display("TRAP");
            $display("FAIL");
            $stop();
        end
        $fflush();
    end
