// demo the ALS-U modbus client
#include <stdint.h>
#include "settings.h"
#include "irqs.h"
#include "gpio.h"
#include "print.h"
#include "uart.h"
#include "mb_client.h"
#include "mb_array_map.h"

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

uint16_t reg_map[] = {
    0x0102, 0x0304, 0x0506, 0x0708
};

void mb_write_callback(uint16_t mbRegId, uint16_t mbData)
{
    reg_map[mbRegId] = mbData;
    print_str("CB: ");
    print_hex(mbRegId, 4);
    _putchar(' ');
    print_hex(mbData, 4);
    _putchar('\n');
}

int main(void)
{
    UART_INIT(MODBUS_BASE_UART, MODBUS_BAUDRATE);
    SET_BLANK_RX(1);

    // enable printing raw data (optional, slow!)
    gDebugOutputFlags = DEBOUT_MODBUS;

    set_mb_regs(reg_map, sizeof(reg_map) / sizeof(reg_map[0]));

    _picorv32_irq_enable((1 << MODBUS_IRQ_UART));

    print_str("\n---------------------------------------\n");
    print_str(" test_array_map "); print_str(GIT_VERSION);
    print_str("\n---------------------------------------\n");

    while(1)
        modbusPoll();

    return -1;
}
