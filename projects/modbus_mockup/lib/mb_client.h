// --------------------------------------------------------
//  Low level Modbus client
// --------------------------------------------------------
// Sends and receives modbus-frames with CRC check and symbol timeouts.
// Payload consists of a one-byte function code and a n-byte data block.
//
// Double buffered and interrupt based: A modbus frame can be processed
// while another one is received in parallel
//
// To send a frame, use `sendModbusFrame()`
// To receive a frame, implement the callback `processModbusPayload()`
//
// To map read / write register commands to localbus, use mb_reg_map.c,
// which implements `processModbusPayload()`

#ifndef MB_CLIENT_H
#define MB_CLIENT_H

#include <stdint.h>
#include <stdbool.h>
#include "print.h"
#include "settings.h"

// ------------------------------
//  override these in settings.h
// ------------------------------
// base address of the UART to use (obligatory!)
#ifndef MODBUS_BASE_UART
    #error "`#define MODBUS_BASE_UART xxx` missing from settings.h"
#endif

#ifndef MODBUS_IRQ_UART
    #error "`#define MODBUS_IRQ_UART xxx` missing from settings.h"
#endif


// Client devices are assigned addresses in the range of 1 - 247
// Address 0 is used for the broadcast address, which all client devices recognize.
// I will ignore broadcast addresses
#ifndef MODBUS_CLIENT_ADDRESS
    #define MODBUS_CLIENT_ADDRESS 1
#endif

// Maximum length (in bytes) of a TX or RX Modbus frame
#ifndef MODBUS_BUFFER_SIZE
    #define MODBUS_BUFFER_SIZE (32 * 2 + 5)
#endif

// Minimum IDLE time between Modbus frames [UART chars. / 10]
#ifndef MODBUS_TIMEOUT_CHARS
    #define MODBUS_TIMEOUT_CHARS_TX 32LL
    #define MODBUS_TIMEOUT_CHARS_RX 30LL
#endif

// rs422_uart specific configuration bits
// set TX driver enable
#define SET_DE(val) SET_SFR1(MODBUS_BASE_UART + 0x00010000, 0, 0, val)

// set RX driver disable
#define SET_RE_N(val) SET_SFR1(MODBUS_BASE_UART + 0x00010000, 0, 1, val)

// blank local echo on transmit when set
#define SET_BLANK_RX(val) SET_SFR1(MODBUS_BASE_UART + 0x00010000, 0, 2, val)

// auto-reset DE pin `val` cycles after TX is finished. 0: auto-reset disabled
#define SET_DE_TIMEOUT(val) SET_REG(MODBUS_BASE_UART + 0x00010004, val)

// needs to be called in the ISR for every received char on the modbus UART
void modbus_irq_rx(uint8_t rxDat);

// This function must be called regularly in the main loop.
// handles the timeout between frames and processes complete ones
// Calls processModbusRxFrame() once a valid frame is received
void modbusPoll(void);

// Callback for when a new valid modbus frame is received.
// `*buffer` is the buffer with payload data, `len` its length
// `functionCode` is the modbus function code
// needs to be implemented by user or mb_reg_map.c
void processModbusPayload(uint8_t *buffer, uint16_t len, uint8_t functionCode);

// Send out the payload in *buffer as a valid modbus frame with address,
// functionCode and CRC. Blocks until finished.
// if addByteCnt is True, the number of payload bytes is sent before the payload
void sendModbusFrame(uint8_t *buffer, uint16_t len, uint8_t functionCode, bool addByteCnt);

// Send out the payload in 16 bit *buffer as a valid modbus frame
void sendModbusFrame16(uint16_t *buffer, uint16_t len, uint8_t functionCode, bool addByteCnt);

// Send an exception in response to function code functionCode with exception code exceptionCode
void sendModbusException(uint8_t functionCode, uint8_t exceptionCode);
// --------------------------------------------------------
//  Internal stuff (shared with mb_reg_map.c)
// --------------------------------------------------------
// convert data at `buffer` to a unsigned integer with big endian of len=1..4 bytes
uint32_t extractUint( uint8_t *buffer, uint8_t len );

// convert data at `buffer` to a signed integer with big endian of len=1..4 bytes
int32_t extractInt( uint8_t *buffer, uint8_t len );

// convert `len=1..4` bytes at buffer to an unsigned integer with little endian
uint32_t extractUintLE( uint8_t *buffer, uint8_t len );

// Modbus function codes from http://modbus.org/docs/PI_MBUS_300.pdf
#define MODBUS_READ_COIL_STATUS           1 // groups of 8-bit
#define MODBUS_READ_INPUT_STATUS          2
#define MODBUS_READ_HOLDING_REGISTERS     3 // read multiple 16 bit words, big endian
#define MODBUS_READ_INPUT_REGISTERS       4
#define MODBUS_FORCE_SINGLE_COIL          5
#define MODBUS_PRESET_SINGLE_REGISTER     6
#define MODBUS_READ_EXCEPTION_STATUS      7
#define MODBUS_DIAGNOSTICS                8
#define MODBUS_PROGRAM                    9
#define MODBUS_POLL                      10
#define MODBUS_FETCH_COMM_EVENT_CTR      11
#define MODBUS_FETCH_COMM_EVENT_LOG      12
#define MODBUS_PROGRAM_CONTROLLER        13
#define MODBUS_POLL_CONTROLLER           14
#define MODBUS_FORCE_MULTIPLE_COILS      15
#define MODBUS_PRESET_MULTIPLE_REGISTERS 16 // write multiple 16 bit words, BE
#define MODBUS_REPORT_CLIENT_ID          17
#define MODBUS_PROGRAM_884_M84           18
#define MODBUS_RESET_COMM_LINK           19
#define MODBUS_READ_GENERAL_REFERENCE    20
#define MODBUS_WRITE_GENERAL_REFERENCE   21
#define MODBUS_MASK_WRITE_4X_REGISTER    22
#define MODBUS_READ_WRITE_4X_REGISTERS   23
#define MODBUS_READ_FIFO_QUEUE           24

// Modbus exception code. To be ORed with the received function code
#define MODBUS_EXCEPTION                 0x80

// Modbus exception codes
#define MODBUS_EXCEPTION_ILLEGAL_FUNCTION  0x01
#define MODBUS_EXCEPTION_ILLEGAL_ADDRESS   0x02
#define MODBUS_EXCEPTION_ILLEGAL_VALUE     0x03
#define MODBUS_EXCEPTION_DEVICE_FAILURE    0x04
#define MODBUS_EXCEPTION_ACKNOWLEDGE       0x05
#define MODBUS_EXCEPTION_DEVICE_BUSY       0x06
#define MODBUS_EXCEPTION_MEMORY_PARITY_ERR 0x08

// Minimum time between Modbus frames [CPU_CLK_CYCLES]
#define MODBUS_TIMEOUT_CYCLES_TX (MODBUS_TIMEOUT_CHARS_TX * F_CLK / MODBUS_BAUDRATE)
#define MODBUS_TIMEOUT_CYCLES_RX (MODBUS_TIMEOUT_CHARS_RX * F_CLK / MODBUS_BAUDRATE)

// global debug flags, which control print verbosity
extern unsigned gDebugOutputFlags;
#define DEBOUT_MODBUS   (1 << 0)  // Show raw serial data (noisy)

#endif
