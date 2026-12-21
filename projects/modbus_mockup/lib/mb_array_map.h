//-----------------------------------------------------------------------
// Make an uint16_t array in memory readable over modbus-rtu
//-----------------------------------------------------------------------
// * implements processModbusPayload()
// * keeps modbus register state in an uint16_t array
// * provides a callback for when a register needs to be written

#ifndef MB_ARRAY_MAP_H
#define MB_ARRAY_MAP_H

// Set the array which modbus shall read registers from
void set_mb_regs(uint16_t *arr, unsigned len);

// Called when modbus writes a register. Needs to be implemented by the user.
void mb_write_callback(uint16_t mbRegId, uint16_t mbData);

#endif
