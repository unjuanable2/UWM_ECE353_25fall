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


/** Determine if the EEPROM is busy writing the last
 *  transaction to non-volatile storage
 *
 * @param
 *
 */
void eeprom_wait_for_write(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin)
{
    uint8_t tx_buffer[2];
    uint8_t rx_buffer[2];
    uint8_t status;

    tx_buffer[0] = EEPROM_CMD_RDSR; // RDSR command
    tx_buffer[1] = 0xFF; // dummy byte

    do {
        cyhal_gpio_write(cs_pin, 0);  // CS low
        cyhal_spi_transfer(spi_obj, tx_buffer, 2, rx_buffer, 2, 0xFF);
        cyhal_gpio_write(cs_pin, 1);  // CS high

        status = rx_buffer[1];        // second byte has status register
    } while (status & 0x01);          // bit 0 = WIP -> keep waiting
}


/** Enables Writes to the EEPROM
 *
 * @param
 *
 */
void eeprom_write_enable(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin)
{
    uint8_t tx_buffer[1];   
    uint8_t rx_buffer[1];            // not used, but required for SPI transfer

	tx_buffer[0] = EEPROM_CMD_WREN;

    cyhal_gpio_write(cs_pin, 0);     // Assert CS (active low)
    cyhal_spi_transfer(spi_obj, tx_buffer, 1, rx_buffer, 1, 0xFF);
    cyhal_gpio_write(cs_pin, 1);     // Deassert CS
}

/** Disable Writes to the EEPROM
 *
 * @param
 *
 */
void eeprom_write_disable(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin)
{
	uint8_t tx_buffer[1];   
    uint8_t rx_buffer[1];            // not used, but required for SPI transfer

	tx_buffer[0] = EEPROM_CMD_WRDI;

    cyhal_gpio_write(cs_pin, 0);     // Assert CS (active low)
    cyhal_spi_transfer(spi_obj, tx_buffer, 1, rx_buffer, 1, 0xFF);
    cyhal_gpio_write(cs_pin, 1);     // Deassert CS
}

/** Writes a single byte to the specified address
 *
 * @param address -- 16 bit address in the EEPROM
 * @param data    -- value to write into memory
 *
 */
void eeprom_write_byte(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin, uint16_t address, uint8_t data)
{
    uint8_t tx_buffer[4];
    uint8_t rx_buffer[4];

    tx_buffer[0] = EEPROM_CMD_WRITE;          
    tx_buffer[1] = (address >> 8) & 0xFF;     // high byte
    tx_buffer[2] = address & 0xFF;            // low byte
    tx_buffer[3] = data;                      // data byte

    cyhal_gpio_write(cs_pin, 0);              // Assert CS (active low)
    cyhal_spi_transfer(spi_obj, tx_buffer, 4, rx_buffer, 4, 0xFF);
    cyhal_gpio_write(cs_pin, 1);              // Deassert CS
}


/** Reads a single byte to the specified address
 *
 * @param address -- 16 bit address in the EEPROM
 *
 */
uint8_t eeprom_read_byte(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin, uint16_t address)
{
	uint8_t tx_buffer[4];
    uint8_t rx_buffer[4];

    tx_buffer[0] = EEPROM_CMD_READ;          
    tx_buffer[1] = (address >> 8) & 0xFF;     // high byte
    tx_buffer[2] = address & 0xFF;            // low byte
    tx_buffer[3] = 0xFF;                      // dummy byte

    cyhal_gpio_write(cs_pin, 0);              // Assert CS (active low)
    cyhal_spi_transfer(spi_obj, tx_buffer, 4, rx_buffer, 4, 0xFF);
    cyhal_gpio_write(cs_pin, 1);              // Deassert CS

	return rx_buffer[3];
}