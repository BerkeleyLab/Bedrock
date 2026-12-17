// Do some register request over modbus-rtu and see if there
// is reads / writes on localbus at the expected addresses

`timescale 1 ns / 1 ns

module general_tb;
    `include "../common/common_tb.v"

    // test sequence
    initial begin
        repeat(10) cd();

        // read addr 0x6B - 0x6D, mapped to lb 0x0000 - 0x0002
        wcs(512'h0103006B00037417, 8);
        ecs(512'h010306000000010002F174, 11);

        // read addr 0xBF - 0xC3, mapped to lb 0x0003 - 0x0007
        wcs(512'h010300BF0005B42D, 8);
        ecs(512'h01030A000300040005000600071845, 15);

        // write addr 0xC0 - 0xC2, mapped to lb 0x0004 - 0x0006
        wcs(512'h011000C0000306DEADAFFE198757CC, 15);
        ecs(512'h011000C000038034, 8);

        // read addr 0xC0 - 0xC2, mapped to lb 0x0004 - 0x0006
        wcs(512'h010300C0000305F7, 8);
        ecs(512'h010306DEADAFFE19879505, 11);

        repeat(5) cd();

        if (pass) begin
            $display("PASS");
            $finish();
        end else begin
            $display("FAIL");
            $stop();
        end
    end
endmodule
