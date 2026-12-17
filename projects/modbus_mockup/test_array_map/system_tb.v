// Do some register request over modbus-rtu

`timescale 1 ns / 1 ns

module general_tb;
    `include "../common/common_tb.v"

    // test sequence
    initial begin
        repeat(10) cd();

        // reg_map[1] = 0xAFFEE
        wcs(512'h01060001AFFE247A, 8);
        ecs(512'h01060001AFFE247A, 8);

        // reg_map[2:1] = {0xFFEE, 0xDDCC}
        wcs(512'h01100001000204DDCCFFEE098C, 13);
        ecs(512'h0110000100021008, 8);

        // reg_map[4:2] = {0xFFEE, 0xDDCC, 0xBBAA}
        // out of bounds, expect error flag
        wcs(512'h01100002000306BBAADDCCFFEE7FF6, 15);
        ecs(512'h0190000200032016, 8);

        // Read reg_map[3]
        wcs(512'h010300030001740A, 8);
        ecs(512'h0103020708BBB2, 7);

        // Read reg_map[4]
        // out of bounds, expect error flag
        wcs(512'h010300040001C5CB, 8);
        ecs(512'h0183004130, 5);

        // Read reg_map[3:0]
        wcs(512'h0103000000044409, 8);
        ecs(512'h0103080102DDCCFFEE07082691, 13);

        // Read reg_map[4:0]
        // out of bounds, expect error flag
        wcs(512'h01030000000585C9, 8);
        ecs(512'h0183004130, 5);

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
