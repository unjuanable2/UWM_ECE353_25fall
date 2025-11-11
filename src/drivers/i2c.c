/**
 * @file i2c.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-06
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "i2c.h"

////////////////////////////////////* Global Variables *//////////////////////////////////////
// Define the pointer to the I2C monarch object handle
// - only one I2C monarch for this project
// - only visible within this file
static cyhal_i2c_t * i2c_monarch_obj;
// Every other task in the system will use this I2C monarch object to access the I2C bus

// Define the I2C master configuration structure
cyhal_i2c_cfg_t i2c_monarch_config = {
	CYHAL_I2C_MODE_MASTER, // defined in cyhal_i2c.h
	0, // address is not used for master mode
	I2C_MASTER_FREQUENCY // defined in i2c.h
};

///////////////////////////////////////* Public API *//////////////////////////////////////////
/** 
 * @brief Initialize the I2C bus to the specified module site
 *
 * @param sda The SDA pin
 * @param scl The SCL pin
 * @return cyhal_i2c_t*: Pointer to the I2C object handle
 */
cyhal_i2c_t * i2c_init(cyhal_gpio_t sda, cyhal_gpio_t scl){
	cy_rslt_t rslt;

	i2c_monarch_obj = pvPortMalloc(sizeof(cyhal_i2c_t));
	// Don't use normal malloc in FreeRTOS
	// Since every task has its own memory management scheme
	
	// Initialize I2C master, set the SDA and SCL pins and assign a new clock
	rslt = cyhal_i2c_init(i2c_monarch_obj, sda, scl, NULL);
	if (rslt != CY_RSLT_SUCCESS){
		printf("I2C Init Failed!\r\n");
		return NULL;
	}

	// Configure the I2C resource to be master
	rslt = cyhal_i2c_configure(i2c_monarch_obj, &i2c_monarch_config);
	if (rslt != CY_RSLT_SUCCESS){
		printf("I2C Configure Failed!\r\n");
		return NULL;
	}

	// Return the pointer to I2C object handle
	return i2c_monarch_obj;
}

/**
 * @brief Writes a single byte to the specified register of an I2C subordinate device.
 * @param obj: Pointer to the I2C object handle
 * @param subordinate_address: The address of the subordinate device/ What device on the I2C bus are we talking to?
 * @param reg: The register to write to/ pointer address
 * @param value: The value to write
 * @return cy_rslt_t: Result of the operation
 */
cy_rslt_t i2c_write_u8(cyhal_i2c_t *obj, uint8_t subordinate_address, uint8_t reg, uint8_t value){
	cy_rslt_t rslt = CY_RSLT_SUCCESS;

	uint8_t write_buffer[2];
	write_buffer[0] = reg;   // First byte is the register address
	write_buffer[1] = value; // Second byte is the value to write

	rslt = cyhal_i2c_master_write(obj, subordinate_address, write_buffer, 2, 0, true);
	// cyhal_i2c_master_write has its own way to decode control word (I2C address + R/W bit)
	// timeout = 0 means wait forever for the operation to complete
	// send_stop = true means send a STOP condition after the write operation
	return rslt;
	// Let the caller handle any errors
}

/**
 * @brief Reads a single byte from the specified register of an I2C subordinate device
 * @param obj: Pointer to the I2C object handle
 * @param subordinate_address: The address of the subordinate device/ What device on the I2C bus are we talking to?
 * @param reg: The register to read from/ pointer address
 * @param value: Pointer to the variable to store the read value
 * @return cy_rslt_t: Result of the operation
 */
cy_rslt_t i2c_read_u8(cyhal_i2c_t *obj, uint8_t subordinate_address, uint8_t reg, uint8_t *value){
	cy_rslt_t rslt = CY_RSLT_SUCCESS;

	uint8_t write_buffer = reg;  // First byte is the register address
	rslt = cyhal_i2c_master_write(obj, subordinate_address, &write_buffer, 1, 0, false);
	// send_stop = false means send a REPEATED START after the write operation
	if(rslt != CY_RSLT_SUCCESS){
		return rslt;
	}

	uint8_t read_buffer;
	rslt = cyhal_i2c_master_read(obj, subordinate_address, &read_buffer, 1, 0, true);
	// cyhal_i2c_master_read has its own way to decode control word (I2C address + R/W bit)
	// timeout = 0 means wait forever for the operation to complete
	// send_stop = true means send a STOP condition after the read operation
	if(rslt != CY_RSLT_SUCCESS){
		return rslt;
	}
	*value = read_buffer;

	return rslt;
}

/**
 * @brief Reads two bytes from the specified register of an I2C subordinate device
 * @param obj: Pointer to the I2C object handle
 * @param subordinate_address: The address of the subordinate device/ What device on the I2C bus are we talking to?
 * @param reg: The register to read from/ pointer address
 * @param value: Pointer to the variable to store the read value
 * @return cy_rslt_t: Result of the operation
 */
cy_rslt_t i2c_read_u16(cyhal_i2c_t *obj, uint8_t subordinate_address, uint8_t reg, uint16_t *value){
	cy_rslt_t rslt = CY_RSLT_SUCCESS;

	uint8_t write_buffer = reg;  // First byte is the register address
	rslt = cyhal_i2c_master_write(obj, subordinate_address, &write_buffer, 1, 0, false);
	// send_stop = false means send a REPEATED START after the write operation
	if(rslt != CY_RSLT_SUCCESS){	
		return rslt;
	}	

	uint8_t read_buffer[2];
	rslt = cyhal_i2c_master_read(obj, subordinate_address, read_buffer, 2, 0, true);
	// cyhal_i2c_master_read has its own way to decode control word (I2C address + R/W bit)
	// timeout = 0 means wait forever for the operation to complete
	// send_stop = true means send a STOP condition after the read operation
	if(rslt != CY_RSLT_SUCCESS){
		return rslt;
	}
	// Combine the two bytes into a single uint16_t value
	*value = (uint16_t)(read_buffer[0] << 8) | read_buffer[1];
	// read_buffer[0] is the MSB, read_buffer[1] is the LSB

	return rslt;
}