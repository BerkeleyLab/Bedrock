// demo the ALS-U modbus client
#include <stdint.h>
#include "settings.h"
#include "irqs.h"
#include "timer.h"
#include "gpio.h"
#include "print.h"
#include "uart.h"
#include "mb_client.h"
#include "mb_reg_map.h"

//-----------------------------------------------------------------------
// The modbus register mapping table
//-----------------------------------------------------------------------
// Maps modbus registers to localbus addresses
// Rudimentary access control, arrays and 16 bit to 32 bit conv. are supported
//
// TODO test compatibility with 5069-SERIAL
// https://literature.rockwellautomation.com/idc/groups/literature/documents/um/5069-um003_-en-p.pdf

mappingEntry_t mapArray[] = {
//   mbStart, mbLen,  lbStart,     flags
    {0x0000,   0x80,  0,           0},          // 000 - 07F: 128 regs mapped to 16 bit LB words
    {0x0080,  0x100,  0x80,        LB_32_BIT},  // 080 - 17F: 256 regs mapped to 32 bit LB words
    {0x0200,  0x001,  LB_BTNS,     READ_ONLY},
    {0x0300,  0x001,  LB_LEDS,     0},
    {0x0400,  0x001,  LB_LED_R,    0},
    {0x0500,  0x001,  LB_LED_G,    0},
    {0x0600,  0x001,  LB_LED_B,    0},
    {0x0700,  0x002,  LB_CYCLES_L, READ_ONLY | LB_32_BIT},  // read latches L & H value
    {0x0702,  0x002,  LB_CYCLES_H, READ_ONLY | LB_32_BIT},
    {0x0800,  0x001,  LB_XADC_AL,  READ_ONLY},
    {0x0900,  0x020,  LB_XADC,     READ_ONLY}
};

// hook for all print_* functions
void _putchar(char c)
{
    UART_PUTC(BASE_UART0, c);
}

// called for all 32 interrupts
// irqs = q1 = bitmask of all IRQs to be handled
uint32_t *irq(uint32_t *regs, uint32_t irqs)
{
    // Modbus byte received
    if (irqs & (1 << MODBUS_IRQ_UART))
        modbus_irq_rx(UART_GETC(MODBUS_BASE_UART));

    // char on debug UART received, ctrl + T = soft-reset
    if (irqs & (1 << IRQ_UART0_RX))
        if (UART_GETC(BASE_UART0) == 0x14)
            _picorv32_irq_reset();

    return regs;
}

int main(void)
{
    UART_INIT(BASE_UART0, BOOTLOADER_BAUDRATE);
    UART_INIT(MODBUS_BASE_UART, MODBUS_BAUDRATE);
    SET_BLANK_RX(1);

    // enable printing raw data (optional, slow!)
    gDebugOutputFlags = DEBOUT_MODBUS | DEBOUT_LBREAD | DEBOUT_LBWRITE;
    // gDebugOutputFlags = DEBOUT_LBREAD | DEBOUT_LBWRITE;


    mb_set_map_table(mapArray, sizeof(mapArray) / sizeof(mapArray[0]));

    _picorv32_irq_enable((1 << MODBUS_IRQ_UART) | (1 << IRQ_UART0_RX));

    print_str("\n---------------------------------------\n");
    print_str(" modbus_mockup "); print_str(GIT_VERSION);
    print_str("\n---------------------------------------\n");
    print_str("CTRL+T for reset ...\n");

    unsigned cycle=0;
    // uint8_t bla[] = {0xde, 0xad, 0xbe, 0xef};
    while(1) {
        modbusPoll();
        cycle++;

        // DELAY_MS(200);
        // sendModbusFrame(bla, sizeof(bla), 3, false);
        // print_dec(cycle); _putchar('\n');
    }

    return -1;
}
