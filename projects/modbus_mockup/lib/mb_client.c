#include <stdbool.h>
#include "settings.h"
#include "sfr.h"
#include "uart.h"
#include "timer.h"
#include "print.h"
#include "irqs.h"
#include "mb_client.h"

unsigned gDebugOutputFlags = 0;

enum{
    IDLE,         //IDLE timer has expired. Ready for receiving a new frame
    RX_FRAME,     //IDLE timer is running. In the process of receiving a frame
    REJECT_FRAME  //Wait until the end of this frame
} g_modBusState = IDLE;

// print a character to UART and optionally to debug output
static void modbusPutC(uint8_t c)
{
    UART_PUTC(MODBUS_BASE_UART, c);
    if (gDebugOutputFlags & DEBOUT_MODBUS) {
        print_hex(c, 2);
        _putchar(' ');
    }
}

// convert `len=1..4` bytes at buffer to an unsigned integer with big endian
uint32_t extractUint(uint8_t *buffer, uint8_t len)
{
    uint32_t tmp=0;
    while (len-->0) {
        tmp |= (*buffer++)<<(len*8);
    }
    return tmp;
}

// convert `len=1..4` bytes at buffer to an unsigned integer with little endian
uint32_t extractUintLE(uint8_t *buffer, uint8_t len)
{
    uint32_t tmp=0;
    for (uint8_t i=0; i<len; i++) {
        tmp |= (*buffer++)<<(i*8);
    }
    return tmp;
}

// convert `len=1..4` bytes at buffer to a signed integer with big endian
int32_t extractInt(uint8_t *buffer, uint8_t len)
{
    int32_t tmp=0;
    while (len-->0) {
        tmp |= (*buffer++)<<(len*8);
    }
    return tmp;
}

uint16_t gRunningCrc = 0xFFFF;  // Global variable to keep CRC state
#define resetRunnningCRC() {gRunningCrc = 0xFFFF;}

// Stolen and modified from E. Williams Arduino code
// This one operates on byte streams and keeps state in gRunningCrc
void runningCRC(uint8_t inputByte)
{
    gRunningCrc ^= inputByte;
    for (uint8_t b=0; b<=7; b++)  // For each bit in the byte
        gRunningCrc = (gRunningCrc & 1) ? ((gRunningCrc >> 1) ^ 0xA001) : (gRunningCrc >> 1);
}

// Output a character to UART and update CRC state
static void putCRC(uint8_t inputByte)
{
    runningCRC(inputByte);
    modbusPutC(inputByte);
}

// CRC calculation over a complete buffer
uint16_t calculateCRC(uint8_t *buffer, uint16_t frameLen)
{
    resetRunnningCRC();
    while (frameLen-->0) {  // For each byte in the buffer
        runningCRC(*buffer++);
    }
    return gRunningCrc;
}

// Check the received modbus frame. If it is okay, call processModbusPayload()
void processModbusRxFrame(uint8_t *buffer, uint16_t len)
{
    if (gDebugOutputFlags & DEBOUT_MODBUS) {
        print_str("   > ");
        hexDump(buffer, len);
    }

    if (len < 4) {
        print_str("E0\n");
        return;
    }

    uint8_t address = buffer[0];
    uint8_t functionCode = buffer[1];
    uint16_t calcCRC, rxCRC;
    // Ignore broadcast address 0
    if (!(address == MODBUS_CLIENT_ADDRESS)) {
        print_str("E1\n");
        return;
    }

    // Recover the 16 bit CRC checksum from Buffer
    rxCRC = extractUintLE(&buffer[len - 2], 2);

    // Exclude received CRC word from checksum calculation
    calcCRC = calculateCRC(buffer, len - 2);
    if (rxCRC != calcCRC) {
        print_str("E2\n");
        return;
    }

    // Hand over the payload to user callback
    processModbusPayload(&buffer[2], len - 4, functionCode);
}

// Send out byte buffer as valid modbus frame.
void sendModbusFrame(uint8_t *buffer, uint16_t len, uint8_t functionCode, bool addByteCnt)
{
    if (gDebugOutputFlags & DEBOUT_MODBUS)
        print_str("   < ");

    resetRunnningCRC();
    SET_DE_TIMEOUT(0);
    SET_DE(1);
    delayCycles(MODBUS_TIMEOUT_CYCLES_TX);

    putCRC(MODBUS_CLIENT_ADDRESS);
    putCRC(functionCode);

    // Payload Byte Count field. Not always there. Hopefully len <= 255 :p
    if (addByteCnt)
        putCRC(len);

    while (len-- > 0)
        putCRC(*buffer++);

    modbusPutC(gRunningCrc & 0xFF);// Add CRC low byte
    modbusPutC(gRunningCrc >> 8);  // Add CRC high byte

    // while(UART_TX_IS_BUSY(MODBUS_BASE_UART));
    // SET_DE(0);
    // Auto-reset DE some time after transmission is finished
    SET_DE_TIMEOUT(MODBUS_TIMEOUT_CYCLES_TX);

    if (gDebugOutputFlags & DEBOUT_MODBUS)
        print_str("\n");
}

void sendModbusException(uint8_t functionCode, uint8_t exceptionCode) {
    if (gDebugOutputFlags & DEBOUT_MODBUS)
        print_str("   ! ");

    resetRunnningCRC();
    SET_DE_TIMEOUT(0);
    SET_DE(1);
    delayCycles(MODBUS_TIMEOUT_CYCLES_TX);

    putCRC(MODBUS_CLIENT_ADDRESS);
    putCRC(functionCode | MODBUS_EXCEPTION);
    putCRC(exceptionCode);
    modbusPutC(gRunningCrc & 0xFF);// Add CRC low byte
    modbusPutC(gRunningCrc >> 8);  // Add CRC high byte

    // Auto-reset DE some time after transmission is finished
    SET_DE_TIMEOUT(MODBUS_TIMEOUT_CYCLES_TX);

    if (gDebugOutputFlags & DEBOUT_MODBUS)
        print_str("\n");
    return;
}

// Send out 16 bit word buffer as valid modbus frame. Stupid big-endian modbus
void sendModbusFrame16(uint16_t *buffer, uint16_t len, uint8_t functionCode, bool addByteCnt)
{
    if (gDebugOutputFlags & DEBOUT_MODBUS)
        print_str("   < ");

    resetRunnningCRC();
    SET_DE_TIMEOUT(0);
    SET_DE(1);
    delayCycles(MODBUS_TIMEOUT_CYCLES_TX);

    putCRC(MODBUS_CLIENT_ADDRESS);
    putCRC(functionCode);

    // Payload Byte Count field. Not always there. Hopefully len <= 255 :p
    if (addByteCnt)
        putCRC(len * 2);

    while (len-- > 0) {
        putCRC(*buffer >> 8);
        putCRC(*buffer);
        buffer++;
    }

    modbusPutC(gRunningCrc & 0xFF);// Add CRC low byte
    modbusPutC(gRunningCrc >> 8);  // Add CRC high byte

    // Auto-reset DE some time after transmission is finished
    SET_DE_TIMEOUT(MODBUS_TIMEOUT_CYCLES_TX);

    if (gDebugOutputFlags & DEBOUT_MODBUS)
        print_str("\n");
}

// double-buffer modbus frames: IRQ writes in one, main-loop reads the other
uint8_t g_modbusData[2][MODBUS_BUFFER_SIZE];
unsigned g_ping_pong = 0; // which buffer is currently written to
unsigned g_nBytesReceived = 0;

// after 3.5 characters of silence a modbus frame has been received completely
// then flip the double-buffer and call processModbusRxFrame()
void modbusPoll()
{
    switch(g_modBusState) {
        case IDLE:
        break;

        case RX_FRAME:
        case REJECT_FRAME:
            // disable irqs so they don't mess with the rx buffer
            _picorv32_irq_disable((1 << MODBUS_IRQ_UART));

            // If frame timeout expired, process or reject the received frame
            if (getTimer() > MODBUS_TIMEOUT_CYCLES_RX) {
                // save current buffer state
                bool doProcess = (g_modBusState == RX_FRAME);
                unsigned len = g_nBytesReceived;

                // route received chars into the other buffer
                g_ping_pong ^= 1;
                g_modBusState = IDLE;
                _picorv32_irq_enable((1 << MODBUS_IRQ_UART));

                // now processing can happen in parallel with receiving
                if (doProcess)
                    processModbusRxFrame(g_modbusData[g_ping_pong ^ 1], len);
                else
                    print_str("E3\n");
                return;
            }
            _picorv32_irq_enable((1 << MODBUS_IRQ_UART));
        break;

        default:
            print_str("E4\n");
            g_modBusState = IDLE;
            // __asm__("ebreak");
    }
}

// called by UART1_RX ISR to fill the `g_modbusData` buffer
void modbus_irq_rx(uint8_t rxDat)
{
    // points to next free space in the buffer
    static uint8_t *writePointer = NULL;

    resetTimer();  // reset 3.5 character timeout

    switch(g_modBusState) {
        // 1st byte of a new modbus message. Initialize buffer.
        case IDLE:
            writePointer = g_modbusData[g_ping_pong];
            g_nBytesReceived = 0;
            g_modBusState = RX_FRAME;
            // deliberately continue with RX_FRAME
            __attribute__ ((fallthrough));

        // 2nd to N-th byte
        case RX_FRAME:
            // check if there's space in modbusData and append the data
            if (g_nBytesReceived < MODBUS_BUFFER_SIZE) {
                *writePointer++ = rxDat;
                g_nBytesReceived++;
            } else {
                // Buffer overrun. Reject complete frame.
                g_modBusState = REJECT_FRAME;
            }
            break;

        case REJECT_FRAME:
            // all received characters of this frame go in the garbage!
            return;

        default:
            print_str("E4\n");
            g_modBusState = IDLE;
            // __asm__("ebreak");
    }
}
