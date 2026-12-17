# modbus_mockup

Mockup device to test interfacing with Allan Bradley PLCs over modbus-RTU.

Contains a modbus-client library, which is used in ALS MO and AR LLRF.

# Building
  * needs `bedrock`, set include path in Makefile. Also needs a [RISC-V toolchain](https://gitlab.lbl.gov/hdl-libraries/bedrock/-/blob/master/build-tools/riscv_meta.sh) installed
  * there's 3 software test-benches, demonstrating and testing the clients features ...
    * `make -C test_client` for sending raw modbus frames (independent of localbus)
    * `make -C test_array_map` for mapping a uint16 array to modbus
    * `make -C test_reg_map` for the table based modbus register <--> localbus register mapping

# Running on hardware
  * `make -C cmod_a7` builds a the demo project for CMOD_A7, needs Vivado in the PATH
  * `cmod_a7/config.sh` configures the CMOD_A7 with openocd
  * `cmod_a7/flash.sh` writes the bin-file to on-board flash. [See also](http://blog.lambdaconcept.com/doku.php?id=products:jtagserial_programmer).
  * there's debug output on the CMOD USB serial port at 921600 baud/s
  * Picorv can be reset with 2 x CTRL + T in miniterm.py
  * For a modbus demo, connect a FTDI 3.3 V USB serial cable to PIO1 and PIO2 of the CMOD
  * [This worksheet](cmod_a7/modbus_test.ipynb) simulates the PLC and demonstrates some of the implemented features

# Modbus addresses (16 bit registers)

    0x0000 - 0x007F 128 x 16 bit registers, no special function [R/W]
    0x0080 - 0x017F 128 x 32 bit registers, can only be accessed in pairs [R/W]
    0x0200          BTNS     2 bit button state [R]
    0x0300          LEDS     2 bit green leds (on / off) [W]
    0x0400          LED_R    16 bit red LED PWM value [R/W]
    0x0500          LED_G    16 bit green LED PWM value [R/W]
    0x0600          LED_B    16 bit blue LED PWM value [R/W]
    0x0700 - 0x0701 CYCLES_L lower half of 64 bit cycle count, read first [R]
    0x0702 - 0x0702 CYCLES_H upper half of 64 bit cycle count, read second [R]
    0x0800          XADC_AL  16 bit XADC alarm register, not used [R]
    0x0900          temperature, use `val / 2^16 * 503.975 - 273.15` to get [degC] [R]
    0x0901          vcc_int, use `val / 2^16 * 3` to get [V], 1.000 V nominal [R]
    0x0902          vcc_aux, 1.800 V nominal [R]
    0x0906          vcc_bram, 1.000 V nominal [R]
    0x0914          analog input ain_15: use `val / 2^16 * 3.3` to get [V] [R]
    0x091C          analog input ain_16 [R]

# Error codes

These may appear in the serial debug output

    E0    processModbusRxFrame(): Need at least 4 bytes
    E1    processModbusRxFrame(): Wrong address
    E2    processModbusRxFrame(): Bad CRC
    E3    modbusPoll(): Buffer overflow, frame rejected
    E4    modbusPoll(): !!! INVALID STATE !!! this should never happen

    E7    processModbusPayload(MODBUS_PRESET_MULTIPLE_REGISTERS): Bad payload length
    E8    processModbusPayload(): Unimplemented function code
    E9    no localbus mapping found for modbus register
    E10   putLocalBusData(): trying to write to a read-only register
    E12   fetchLocalBusData(): Requested 32 bit value in a non-atomic way (missing upper word)
    E13   internal buffer overflow, increase MODBUS_BUFFER_SIZE
    E14   putLocalBusData(): Trying to put 32 bit value in a non-atomic way (missing upper word)
    E15   warning, un-aligned 32 bit access, forcing address LSB to zero
