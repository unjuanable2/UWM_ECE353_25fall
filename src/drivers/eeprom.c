/**
 * @file eeprom.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2023-10-24
 * 
 * @copyright Copyright (c) 2023
 * 
 */
#include "eeprom.h"
#include "cyhal_hw_types.h"
#include <sys/types.h>

/**
 * @brief Waits for the EEPROM to complete its current write operation.
 * The EEPROM cannot accept new data until the previous write operation completes.
 * 
 * @param spi_obj Pointer to the SPI object used for communication.
 * @param cs_pin Chip select pin for the EEPROM.
 */
void eeprom_wait_for_write(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin){
	uint8_t tx_buffer[2];
	uint8_t rx_buffer[2]; // The first byte is dummy, and the second byte contains status register
	tx_buffer[0] = EEPROM_CMD_RDSR; // Command to read status register
	tx_buffer[1] = 0x00; // Dummy byte

	do {
		// Pull cs_pin low to select the EEPROM
		cyhal_gpio_write(cs_pin, 0);
		// Perform SPI transfer
		cyhal_spi_transfer(spi_obj, tx_buffer, 2, rx_buffer, 2, 0xFF);
		// Pull cs_pin high to deselect the EEPROM
		cyhal_gpio_write(cs_pin, 1);
		// After the transfer, rx_buffer[1] contains the status register
	} while (rx_buffer[1] & 0x01); // check the WIP bit
}

/** 
 * @brief Enables Writes to the EEPROM (Set WEL bit in status register to 1)
 *
 * @param spi_obj Pointer to the SPI object used for communication.
 * @param cs_pin Chip select pin for the EEPROM.
 */
void eeprom_write_enable(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin){
	uint8_t tx_buffer[1];
	tx_buffer[0] = EEPROM_CMD_WREN; // Command to enable write

	// Pull cs_pin low to select the EEPROM
	cyhal_gpio_write(cs_pin, 0);
	// Perform SPI transfer
	cyhal_spi_transfer(spi_obj, tx_buffer, 1, NULL, 0, 0xFF);
	// rx_buffer is NULL because we don't care about received data (1byte) here
	// Pull cs_pin high to deselect the EEPROM
	cyhal_gpio_write(cs_pin, 1);

	// After this command, the WEL bit in the status register should be set to 1.
}

/** 
 * @brief Disables Writes to the EEPROM (Clear WEL bit in status register to 0)
 *
 * @param spi_obj Pointer to the SPI object used for communication.
 * @param cs_pin Chip select pin for the EEPROM.
 */
void eeprom_write_disable(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin){
	uint8_t tx_buffer[1];
	tx_buffer[0] = EEPROM_CMD_WRDI; // Command to disable write

	// Pull cs_pin low to select the EEPROM
	cyhal_gpio_write(cs_pin, 0);
	// Perform SPI transfer
	cyhal_spi_transfer(spi_obj, tx_buffer, 1, NULL, 0, 0xFF);
	// rx_buffer is NULL because we don't care about received data (1byte) here
	cyhal_gpio_write(cs_pin, 1);

	// After this command, the WEL bit in the status register should be cleared to 0.
}

/** 
 * @brief Writes a single byte to the specified address
 * The WREN command must be sent before calling this function.
 *
 * @param address -- 16 bit address in the EEPROM
 * @param data    -- value to write into memory
 *
 */
void eeprom_write_byte(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin, uint16_t address, uint8_t data){
	uint8_t tx_buffer[4];
	tx_buffer[0] = 0x02; // WRITE command
	tx_buffer[1] = (address >> 8) & 0xFF; // High byte of address
	tx_buffer[2] = address & 0xFF; // Low byte of address
	tx_buffer[3] = data; // Data byte to write

	// Pull cs_pin low to select the EEPROM
	cyhal_gpio_write(cs_pin, 0);
	// Perform SPI transfer
	cyhal_spi_transfer(spi_obj, tx_buffer, 4, NULL, 0, 0xFF);
	// rx_buffer is NULL because we don't care about received data (4bytes) here
	// Pull cs_pin high to deselect the EEPROM
	cyhal_gpio_write(cs_pin, 1);
}

/**
 * @brief Reads a single byte to the specified address
 *
 * @param address -- 16 bit address in the EEPROM
 *
 */
uint8_t eeprom_read_byte(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin, uint16_t address){
	uint8_t tx_buffer[4];
	uint8_t rx_buffer[4]; // The first 3 bytes are dummy, and the fourth byte contains the data read
	tx_buffer[0] = EEPROM_CMD_READ; // READ command
	tx_buffer[1] = (address >> 8) & 0xFF; // High byte of address
	tx_buffer[2] = address & 0xFF; // Low byte of address
	tx_buffer[3] = 0x00; // Dummy byte for read

	// Pull cs_pin low to select the EEPROM
	cyhal_gpio_write(cs_pin, 0);
	// Perform SPI transfer
	cyhal_spi_transfer(spi_obj, tx_buffer, 4, rx_buffer, 4, 0xFF);
	// Pull cs_pin high to deselect the EEPROM
	cyhal_gpio_write(cs_pin, 1);

	// The data read from the EEPROM is in rx_buffer[3]
	return rx_buffer[3];
}