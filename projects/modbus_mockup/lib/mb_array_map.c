#include "print.h"
#include "common.h"
#include "mb_client.h"
#include "mb_array_map.h"

static uint16_t *mb_regs = NULL;
static unsigned mb_regs_len = 0;

// Set the array which modbus shall read registers from
// (writes happen in callback)
void set_mb_regs(uint16_t *arr, unsigned len)
{
	mb_regs = arr;
	mb_regs_len = len;
}

void processModbusPayload(uint8_t *buffer, uint16_t len, uint8_t functionCode)
{
	uint16_t mbRegId, nRegs, mbData;
	unsigned byteCount, pl_len;
	switch (functionCode) {
		case MODBUS_READ_HOLDING_REGISTERS:
			// for Horner: zero based, in 16 bit words, with offset 3000
			// for AB: zero based, in 16 bit words, no offset ?
			mbRegId = extractUint(&buffer[0], 2);

			// number of registers to read
			nRegs = extractUint(&buffer[2], 2);

			if (nRegs == 0 || mbRegId + nRegs > mb_regs_len) {
				print_str("E9\n");
				sendModbusException(functionCode, MODBUS_EXCEPTION_ILLEGAL_ADDRESS);
			} else {
				// Response: <ID><Fct><nBytes><data><crc>
				sendModbusFrame16(&mb_regs[mbRegId], nRegs, functionCode, 1);
			}

			break;

		case MODBUS_PRESET_SINGLE_REGISTER:
			mbRegId = extractUint(&buffer[0], 2);
			mbData = extractUint(&buffer[2], 2);

			if (mbRegId >= mb_regs_len) {
				print_str("E9\n");
				sendModbusException(functionCode, MODBUS_EXCEPTION_ILLEGAL_ADDRESS);
			} else {
				mb_write_callback(mbRegId, mbData);
				// Response: <ID><Fkt><mbRegId><reg_data><crc>
				sendModbusFrame(buffer, 4, functionCode, 0);
			}

			break;

		case MODBUS_PRESET_MULTIPLE_REGISTERS:
			mbRegId = extractUint(&buffer[0], 2);
			nRegs = extractUint(&buffer[2], 2);

			// Used for error checking only
			byteCount = buffer[4];
			pl_len = len - 5;

			// Do a sanity check if all the byte / register counts match up
			if (pl_len != byteCount || pl_len != nRegs * 2) {
				print_str("E7\n");
				// Legal to not respond to mangled packets
			} else if (nRegs == 0 || (mbRegId + nRegs) > mb_regs_len) {
				print_str("E9\n");
				sendModbusException(functionCode, MODBUS_EXCEPTION_ILLEGAL_ADDRESS);
			} else {
				for (unsigned i=0; i<nRegs; i++) {
					mbData = extractUint(&buffer[5 + i * 2], 2);
					mb_write_callback(mbRegId + i, mbData);
				}
				// Response: <ID><Fkt><mbRegId><nRegs><crc>
				sendModbusFrame(buffer, 4, functionCode, 0);
			}

			break;

		default:
			print_str("E8[");
			print_hex(functionCode, 2);
			print_str("]\n");
			sendModbusException(functionCode, MODBUS_EXCEPTION_ILLEGAL_FUNCTION);
	}
}
