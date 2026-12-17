// --------------------------------------------------------
//  Low level Modbus client library
// --------------------------------------------------------
// * implements processModbusPayload()
// * Uses a lookup-table to map modbus register ranges to localbus addresses.
// * One entry needs to map >= one Modbus register (16 bit) to one lb address
// * Blocks of registers can be mapped to blocks of localbus addresses

#ifndef INLK_DSP_MAP_H
#define INLK_DSP_MAP_H

#include <stddef.h>
#include <stdint.h>
#include "settings.h"

// ------------------------------
//  override these in settings.h
// ------------------------------
// base address of the localbus bridge (obligatory!)
#ifndef BASE_LOCALBUS
    #error "`#define BASE_LOCALBUS xxx` missing from settings.h"
#endif

typedef struct {
    uint16_t mbStart;   // The modbus register number (R100)
    uint16_t mbLen;     // The number of modbus registers to map (16 bits each)
    uint32_t lbStart;   // The localbus address to map to
    uint8_t  flags;     // Flags influencing the operating mode
} mappingEntry_t;

// to specify a Horner style %R100 tag in the mapping table: {R(100), ...}
// #define R(x) (x - 1 + 3000)

//-----------------------------------------------------------------------
// Flags
//-----------------------------------------------------------------------
// pack 2 modbus registers in one 32 bit localbus address
// without LB_32_BIT: map N modbus (16 bit) registers to N   localbus (32 bit) addresses (high word always zero)
//    with LB_32_BIT: map N modbus (16 bit) registers to N/2 localbus (32 bit) addresses (first low then high word)
#define LB_32_BIT    (1 << 0)

// Modbus writes are ignored
#define READ_ONLY    (1 << 1)

// Hand over received Modbus register to the user for processing.
// Calls specialCaseWriteCallback(uint16_t mbReg, uint32_t mbData),
// which shall be implemented by the user
#define SPECIAL_CASE (1 << 2)

#define DEBOUT_LBREAD   (1 << 1)  // Show every localbus read operation (noisy)
#define DEBOUT_LBWRITE  (1 << 2)  // Show every localbus write operation

//-----------------------------------------------------------------------
// Register mapping table
//-----------------------------------------------------------------------
// The table for mapping blocks of Modbus registers to blocks of localbus addresses.
// Initialized in inlk_dsp_mapping.c
void mb_set_map_table(mappingEntry_t *table, unsigned len);

// optionally override this function to customize register offsets
extern uint16_t convertModbusAddress(uint16_t receivedAddress);

//-----------------------------------------------------------------------
// Special case callbacks
//-----------------------------------------------------------------------
// callback function for a MB register write when the SPECIAL_CASE flag is set
extern void specialCaseWriteCallback(uint16_t mbRegId, uint32_t mbData);

// callback function for a MB register read when the SPECIAL_CASE flag is set
extern uint32_t specialCaseReadCallback(uint16_t mbRegId);


void setRegLb(uint32_t reg, uint32_t val);
uint32_t getRegLb(uint32_t reg);

#endif
