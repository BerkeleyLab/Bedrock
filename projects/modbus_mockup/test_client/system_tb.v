// test low level modbus request: timing, CRC and framing errors

`timescale 1 ns / 1 ns

module general_tb;
    `include "../common/common_tb.v"

    // test sequence
    initial begin
        repeat(10) cd();
        // valid request: expect DJB2 hashed payload returned in a modbus frame
        wcs(64'h010300630003F5D5, 8);
        ecs(64'h0103A3B4350030F8, 8);
        wcs(64'h010300630003F5D5, 8);
        ecs(64'h0103A3B4350030F8, 8);

        // message too short: expect no response and E0 on debug
        wcs(24'h010300, 3);
        repeat(4) cd();

        // invalid address: expect no response and E1 on debug
        wcs(64'h020300630003F5D5, 8);
        repeat(4) cd();

        // invalid CRC: expect no response and E2 on debug
        wcs(64'h010301630003F5D5, 8);
        repeat(4) cd();

        // buffer overrun: expect no response and E3 on debug (no hex dump)
        wcs(512'h010300630003F5D5, 32 * 2 + 6);
        repeat(4) cd();

        // valid request: expect DJB2 hashed payload returned in a modbus frame
        wcs(512'h011000BF000306DEADAFFE198765D7, 15);
        ecs(512'h011096D80B11AA86, 8);

        if (pass) begin
            $display("PASS");
            $finish();
        end else begin
            $display("FAIL");
            $stop();
        end
    end
endmodule
