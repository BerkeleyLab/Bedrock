// demo the ALS-U modbus client
#include <stdint.h>
#include "settings.h"
#include "irqs.h"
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
//   mbStart, mbLen, lbStart,    flags
    {0x6B,    3,     0,          0},
    {0xBF,    10,    3,          0},
};

// hook for all print_* functions
void _putchar(char c)
{
    SET_GPIO8(BASE_GPIO, GPIO_OUT_REG, 0, c);
}

// called for all 32 interrupts
// irqs = q1 = bitmask of all IRQs to be handled
uint32_t *irq(uint32_t *regs, uint32_t irqs)
{
    // Modbus byte received
    if (irqs & (1 << MODBUS_IRQ_UART))
        modbus_irq_rx(UART_GETC(MODBUS_BASE_UART));

    return regs;
}

int main(void)
{
    UART_INIT(MODBUS_BASE_UART, MODBUS_BAUDRATE);
    SET_BLANK_RX(1);

    // enable printing raw data (optional, slow!)
    gDebugOutputFlags = DEBOUT_MODBUS | DEBOUT_LBREAD | DEBOUT_LBWRITE;

    mb_set_map_table(mapArray, sizeof(mapArray) / sizeof(mapArray[0]));

    _picorv32_irq_enable((1 << MODBUS_IRQ_UART));

    print_str("\n---------------------------------------\n");
    print_str(" test_reg_map "); print_str(GIT_VERSION);
    print_str("\n---------------------------------------\n");

    while(1)
        modbusPoll();

    return -1;
}
