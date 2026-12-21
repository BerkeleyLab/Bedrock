// demo the ALS-U modbus client
#include <stdint.h>
#include "settings.h"
#include "gpio.h"
#include "irqs.h"
#include "print.h"
#include "uart.h"
#include "mb_client.h"

// hook for all print_* functions
void _putchar(char c)
{
    SET_GPIO8(BASE_GPIO, GPIO_OUT_REG, 0, c);
}

static uint32_t mkhash(uint32_t a, uint32_t b)
{
    return ((a << 5) + a) ^ b;  // The XOR version of DJB2
}

// Called by modbusPoll() when a new _valid_ modbus frame was received.
void processModbusPayload(uint8_t *buffer, uint16_t len, uint8_t functionCode)
{
    // hash the received frame and send it back to testbench for verification
    unsigned hash = functionCode;
    for (unsigned i=0; i<len; i++)
        hash = mkhash(hash, buffer[i]);
    sendModbusFrame((uint8_t *)&hash, 4, functionCode, false);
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
    gDebugOutputFlags = DEBOUT_MODBUS;

    _picorv32_irq_enable(1 << MODBUS_IRQ_UART);

    print_str("\n---------------------------------------\n");
    print_str(" test_client "); print_str(GIT_VERSION);
    print_str("\n---------------------------------------\n");

    while(1)
        modbusPoll();

    return -1;
}
