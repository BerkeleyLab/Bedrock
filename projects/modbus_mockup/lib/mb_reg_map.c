//-----------------------------------------------------------------------
// Library for mapping [ Modbus register numbers --> Localbus address ]
//-----------------------------------------------------------------------
// Originally written to connect to a Horner PLC
// Reads will respect the grouping of each transaction and read whole blocks
// Write will only write the registers which changed in the PLC, one at a time.
// 32 bit registers are always transmitted in a group
#include "print.h"
#include "common.h"
#include "mb_client.h"
#include "mb_reg_map.h"

mappingEntry_t *g_maps = NULL;
unsigned g_maps_len = 0;

void mb_set_map_table(mappingEntry_t *table, unsigned len)
{
    if (len > 0 && table) {
        g_maps = table;
        g_maps_len = len;
    }
}

// -------------------------------------------------------
//  to be optionally overwritten for custom functionality
// -------------------------------------------------------
__attribute__((weak)) void specialCaseWriteCallback(uint16_t mbRegId, uint32_t mbData)
{
    (void)(mbRegId);    // to avoid compiler warning `unused parameter`
    (void)(mbData);
}

// to be optionally overwritten for custom functionality
__attribute__((weak)) uint32_t specialCaseReadCallback(uint16_t mbRegId)
{
    (void)(mbRegId);
    return 0;
}


//-----------------------------------------------------------------------
// Functions for Localbus memory mapped peripherals access
//-----------------------------------------------------------------------
// reg = localbus address, val = 32 bit data to write
// takes a localbus address and maps it to a picoRV32 MEM address, which must be aligned on 4 byte blocks
uint32_t getRegLb(uint32_t reg)
{
    uint32_t memBusAddr = BASE_LOCALBUS | (reg << 2);

    // Optionally print the localbus access to USB for debugging
    if (gDebugOutputFlags & DEBOUT_LBREAD) {
        print_str("lbRead@0x");
        print_hex(reg, 8);
    }

    uint32_t val = GET_REG(memBusAddr);

    // print value on success (CPU didn't lock up, yay!)
    if (gDebugOutputFlags & DEBOUT_LBREAD) {
        print_str(" (0x");
        print_hex(val, 8);
        print_str(")\n");
    }

    return(val);
}

void setRegLb(uint32_t reg, uint32_t val)
{
    uint32_t memBusAddr = BASE_LOCALBUS | (reg << 2);

    // Optionally print the localbus access to USB for debugging
    if (gDebugOutputFlags & DEBOUT_LBWRITE) {
        print_str("lbWrite@0x");
        print_hex(reg, 8);
    }

    SET_REG(memBusAddr, val);

    if (gDebugOutputFlags & DEBOUT_LBWRITE) {
        print_str(" (0x");
        print_hex(val, 8);
        print_str(")\n");
    }
}

// Takes a received modbus address and tries to match it
// against the ranges defined in g_maps[]
// Returns array index of first match or
// Returns -1 if nothing matches
static int16_t findMappingRule(uint16_t mbStart)
{
    unsigned validMin, validMax;
    if (!g_maps)
        return -1;

    // Linear search through g_maps[] for the entry matching the modbus reg
    for(unsigned i=0; i<g_maps_len; i++) {
        validMin = g_maps[i].mbStart;
        validMax = validMin + g_maps[i].mbLen;
        // if modbusRegister falls in range, we've found a valid mapping!
        if (mbStart >= validMin && mbStart < validMax)
            return i;
    }

    // No mapping found
    return -1;
}

// write an UINT16 to the modbus response buffer
// returns next free bufferPointer if it fits. Returns 0 if it does not fit
static uint8_t *packUint(uint16_t value, uint8_t *buffer, uint8_t *maxBuffer)
{
    if (buffer==0 || (buffer+1) >= maxBuffer) {
        print_str("E13\n");
        return NULL;
    }
    *buffer++ = (value >> 8) & 0xFF;
    *buffer++ = value & 0xFF;
    return buffer;
}

// Fetches mbNregs registers from localbus memory
static uint16_t fetchLocalBusData(uint16_t mbRegId, uint16_t mbNregs, uint8_t *destBuffer, uint16_t bufferSize)
{
    uint8_t adrOffset;
    // Points to the last element of the buffer (for overrun checking)
    uint8_t *maxBuffer = destBuffer + bufferSize;
    int16_t mappingIndex, regsFetched=0;
    uint32_t lbTempData, lbTempAddr;
    mappingEntry_t mapEntry;

    // Loop through each requested register
    for (uint16_t i=0; i<mbNregs; i++) {
        // and try to find a mapping entry for it in the table
        mappingIndex = findMappingRule(mbRegId);

        if (mappingIndex < 0) {
            // No mapping defined for this register
            print_str("E9[%R");
            print_dec(mbRegId);
            print_str("]\n");
            destBuffer = packUint(0, destBuffer, maxBuffer);
            // Put a placeholder 0 in the databuffer for this register
            if (destBuffer == 0) return regsFetched;
            mbRegId++;
            continue;
        }

        mapEntry = g_maps[mappingIndex];
        // Which 16 bit word relative to start of mapping entry is requested?
        adrOffset = mbRegId - mapEntry.mbStart;
        // Read 32 bit word from localbus and pack into 2 modbus registers
        // We assume at this adrOffset is the start of the 32 bit word,
        // we will try to return 2 bytes into the buffer
        if (mapEntry.flags & LB_32_BIT) {
            if (mapEntry.flags & SPECIAL_CASE) {
                // If SPECIAL_CASE flag is set, call user callback to get data
                lbTempData = specialCaseReadCallback(mbRegId);
            } else {
                // Otherwise, read data from localbus
                if (adrOffset % 2)
                    print_str("E15\n");
                lbTempAddr = mapEntry.lbStart + adrOffset / 2;
                lbTempData = getRegLb(lbTempAddr);
            }
            destBuffer = packUint(lbTempData >> 16, destBuffer, maxBuffer);
            if (destBuffer == 0) return regsFetched;
            regsFetched++;
            // we'll process two registers in this iteration
            i++;
            mbRegId++;
            // Do we have one more register requested?
            if (i < mbNregs) {
                // ... then put the lower word there
                destBuffer = packUint(lbTempData & 0xFFFF, destBuffer, maxBuffer);
                if (destBuffer == 0) return regsFetched;
                regsFetched++;
            } else {
                // ... the lower word of the 32 bit was not even requested.
                // Config error on PLC side!
                print_str("E12\n");
                return regsFetched;
            }
        } else {
            // Read 16 bit words from localbus into 16 bit modbus registers
            if (mapEntry.flags & SPECIAL_CASE) {
                // If SPECIAL_CASE flag is set, call user callback to get data
                lbTempData = specialCaseReadCallback(mbRegId);
            } else {
                // Otherwise, read data from localbus
                lbTempAddr = mapEntry.lbStart + adrOffset;
                lbTempData = getRegLb(lbTempAddr) & 0xFFFF;
            }
            destBuffer = packUint(lbTempData, destBuffer, maxBuffer);
            if (destBuffer == 0) return regsFetched;
            regsFetched++;
        }
        mbRegId++;
    }
    return regsFetched;
}

// Puts mbNregs modbus register into the localbus memory
static uint16_t putLocalBusData(uint16_t mbRegId, uint16_t mbNregs, uint8_t *srcBuffer)
{
    uint8_t adrOffset;
    int16_t mappingIndex, regsPut=0;
    uint32_t lbTempData, lbTempAddr;
    mappingEntry_t mapEntry;
    // Loop through each requested register
    for (uint16_t i=0; i<mbNregs; i++) {
        // And try to find a mapping entry for it in the table
        mappingIndex = findMappingRule(mbRegId);
        // No mapping defined for this register. Write nothing to LB
        if (mappingIndex < 0) {
            print_str("E9\n");
            mbRegId++;
            continue;
        }
        mapEntry = g_maps[mappingIndex];
        // Trying to write to a readonly register block
        if (mapEntry.flags & READ_ONLY) {
            print_str("E10\n");
            mbRegId++;
            continue;
        }
        // Which 16 bit word relative to start of mapping entry is requested?
        adrOffset = mbRegId - mapEntry.mbStart;
        // Write 32 bit word to localbus and get data from 2 modbus registers
        if (mapEntry.flags & LB_32_BIT) {
            // We assume at this adrOffset is the start of the 32 bit word, we will try to get the 2 words now
            lbTempData = extractUint(srcBuffer, 2) << 16;
            srcBuffer += 2;
            // we'll process two registers in this iteration
            i++;
            // Is there one more register for the low word?
            if (i < mbNregs) {
                lbTempData |= extractUint(srcBuffer, 2);
                srcBuffer += 2;
            } else {
                // Oops, only the high word has been provided
                print_str("E14\n");
                return regsPut;
            }
            // If SPECIAL_CASE flag is set, hand over the R100 address and the 32 bit modbus data to the user callback, so he can write this wherever he wants
            if (mapEntry.flags & SPECIAL_CASE) {
                specialCaseWriteCallback(mbRegId, lbTempData);
            } else {
                lbTempAddr = mapEntry.lbStart + adrOffset / 2;
                // Set the complete 32 bit word in localbus memory
                setRegLb(lbTempAddr, lbTempData);
            }
            // Complete 32 bit localbus write. 2 Modbus registers have been consumed
            mbRegId++;
            regsPut += 2;
        } else {
            // Read 16 bit registers from modbus into 16 bit wide localbus
            lbTempData = extractUint(srcBuffer, 2);
            srcBuffer += 2;
            if (mapEntry.flags & SPECIAL_CASE) {
                // If SPECIAL_CASE flag is set, hand over the R100 address and the 16 bit modbus data to the user callback, so he can write this wherever he wants
                specialCaseWriteCallback(mbRegId, lbTempData);
            } else {
                lbTempAddr = mapEntry.lbStart + adrOffset;
                // Set the complete 16 bit word in localbus memory
                setRegLb(lbTempAddr, lbTempData);
            }
            regsPut++;
        }
        mbRegId++;
    }
    return regsPut;
}


// Called by modbudPoll() when a new modbus raw payload was received.
// Only function code 3, 6 and 16 are supported
// Data goes / comes from the memory mapped local-bus bridge peripheral
void processModbusPayload(uint8_t *buf, uint16_t len, uint8_t functionCode)
{
    // mbRegId = R100 style modbus register index
    uint16_t mbRegId, nRegs, pl_len, byteCount;
    int16_t regsProcessed;
    // Buffer used to assemble the Modbus response payload
    uint8_t mbTxBuffer[MODBUS_BUFFER_SIZE];
    switch(functionCode) {
        // Read nRegs * 16 bit from localbus
        case MODBUS_READ_HOLDING_REGISTERS:
            // for Horner: zero based, in 16 bit words, with offset 3000
            //  for AB: zero based, in 16 bit words, no offset ?
            mbRegId = extractUint(&buf[0], 2);

            // number of registers to read
            nRegs = extractUint(&buf[2], 2);

            regsProcessed = fetchLocalBusData(
                mbRegId, nRegs, mbTxBuffer, MODBUS_BUFFER_SIZE
            );

            if (regsProcessed != nRegs)
                functionCode |= MODBUS_EXCEPTION;

            // Response: <ID><Fct><nBytes><data><crc>
            sendModbusFrame(mbTxBuffer, regsProcessed * 2, functionCode, 1);
        break;

        // Write 16 bit to localbus
        case MODBUS_PRESET_SINGLE_REGISTER:
            mbRegId = extractUint(&buf[0], 2);
            regsProcessed = putLocalBusData(mbRegId, 1, &buf[2]);
            if (regsProcessed != 1) {
                functionCode |= MODBUS_EXCEPTION;
            }
            // Response: <ID><Fkt><mbRegId><reg_data><crc>
            sendModbusFrame(buf, 4, functionCode, 0);
        break;

        // Write nRegs*16 bit to localbus
        case MODBUS_PRESET_MULTIPLE_REGISTERS:
            mbRegId = extractUint(&buf[0], 2);
            nRegs = extractUint(&buf[2], 2);
            // Used for error checking only
            byteCount = buf[4];
            pl_len = len - 5;
            // Do a sanity check if all the byte / register counts match up
            if (pl_len != byteCount || pl_len != nRegs * 2) {
                print_str("E7\n");
                return;
            }
            regsProcessed = putLocalBusData(mbRegId, nRegs, &buf[5]);
            if (regsProcessed != nRegs) {
                functionCode |= MODBUS_EXCEPTION;
            }
            // Response: <ID><Fkt><mbRegId><nRegs><crc>
            sendModbusFrame(buf, 4, functionCode, 0);
        break;

        default:
            print_str("E8[");
            print_hex(functionCode,2);
            print_str("]\n");
    }
}
