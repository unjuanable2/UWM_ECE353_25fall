/*
 *  Created on: Jan 27, 2023
 *      Author: Joe Krachey
 */

#ifndef EEPROM_H_
#define EEPROM_H_

#include "cy_pdl.h"
#include "cyhal.h"
#include "cybsp.h"
#include "cyhal_hw_types.h"
#include "spi.h"
#include "ece353-pins.h"

/* IO Pins EEPROM */ // defined in ece353-pins.h
//#define PIN_IO_EEPROM_HOLD	P9_3
//#define PIN_IO_EEPROM_WP	P9_4
//#define PIN_SPI_EEPROM_CS   P7_3

// EEPROM Commands
#define EEPROM_CMD_WREN					0x06 // Write Enable
#define EEPROM_CMD_WRDI					0x04 // Write Disable
#define EEPROM_CMD_RDSR					0x05 // Read Status Register
#define EEPROM_CMD_WRSR					0x01 // Write Status Register
#define EEPROM_CMD_READ					0x03 // Read Data from Memory Array
#define EEPROM_CMD_WRITE		        0x02 // Write Data to Memory Array
#define EEPROM_CMD_RDID					0x83 // Read Identification
#define EEPROM_CMD_WRID					0x82 // Write Identification
#define EEPROM_CMD_RDLS					0x83 // Read the Identification Page Lock Status
#define EEPROM_CMD_LID					0x82 // Lock the Identification Page in read-only mode

/* status register format:
[7]: status register write protect
[6:4]: 000
[3:2]: block protect bits
[1]: WEL/write enable latch: 表示“是否已开启写使能”。
  - 当WEL=1时，表示写使能已开启，可以进行写操作。当WEL=0时，表示写使能已关闭，写操作将被忽略。
  - WREN命令会将WEL位置1，
  - 在以下情况会被清0: 
    - WRDI命令会将WEL位置0，
    - Write操作完成后会自动将WEL位置0。
    - 在芯片上电复位Power-up时，WEL会被清0。
[0]: WIP/write in progress
// - When a Write command (WRITE/WRSR/WRID/LID) has been decoded and a write cycle (t_w) is in progress, this bit is set to 1.
// - When this bit is 0, the device is ready to decode a new command.
*/


/** Determine if the EEPROM is busy writing the last
 *  transaction to non-volatile storage
 *
 * @param
 *
 */
void eeprom_wait_for_write(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin);

/** Enables Writes to the EEPROM
 *
 * @param
 *
 */
void eeprom_write_enable(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin);

/** Disable Writes to the EEPROM
 *
 * @param
 *
 */
void eeprom_write_disable(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin);


/** Writes a single byte to the specified address
 *
 * @param address -- 16 bit address in the EEPROM
 * @param data    -- value to write into memory
 *
 */
void eeprom_write_byte(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin, uint16_t address, uint8_t data);

/** Reads a single byte to the specified address
 *
 * @param address -- 16 bit address in the EEPROM
 *
 */
uint8_t eeprom_read_byte(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin, uint16_t address);

#endif /* EEPROM_H_ */
