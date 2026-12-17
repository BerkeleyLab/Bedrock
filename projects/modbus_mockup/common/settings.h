#ifndef SETTINGS_H
#define SETTINGS_H
//-----------------------------
// Global settings file
//-----------------------------
// can be pretty much included by anyone (.S, .c, .h)
// Some of the constants here are expected by the startup script / library files
// and need to be defined even if not used

#define F_CLK                   100000000     // [Hz] for CMODA7

// Base addresses of Peripherals
#define BASE_GPIO               0x01000000
#define BASE_UART0              0x02000000
#define BASE_UART1              0x03000000
#define BASE_LOCALBUS           0x04000000

//IRQ when byte received. Cleared when byte read from UART_RX_REG
#define IRQ_UART0_RX            0x03
#define IRQ_UART1_RX            0x04

// connect modbus client to UART1
#define MODBUS_BASE_UART        BASE_UART1
#define MODBUS_IRQ_UART         IRQ_UART1_RX

// bootloader / debug UART
#define BOOTLOADER_DELAY        (F_CLK / 1000)

#ifdef SIMULATION
    #define MODBUS_BAUDRATE     1000000
#else
    #define MODBUS_BAUDRATE     115200
#endif

// localbus addresses
#define LB_BTNS     0x00100  // 2 bit button state [R]
#define LB_LEDS     0x00101  // 2 bit green leds (on / off) [W]
#define LB_LED_R    0x00102  // 3 x 16 bit LED brightness [W]
#define LB_LED_G    0x00103
#define LB_LED_B    0x00104
#define LB_CYCLES_L 0x00105  // lower half of 64 bit cycle count, latches value [R]
#define LB_CYCLES_H 0x00106  // upper half of 64 bit cycle count [R]
#define LB_XADC_AL  0x00107  // XADC alarm value [R]
#define LB_XADC     0x00200  // 32 x 16 bit XADC memory [R]

#endif
