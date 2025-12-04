/**
 * @file imu.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-09-15
 * 
 * @copyright Copyright (c) 2025
 * 
 */
#include "imu.h"
#include "cy_result.h"
#include "cyhal_hw_types.h"

/**
 * @brief Read a register from the IMU
 * @param reg 
 * @param value 
 */
void imu_write_reg(
    cyhal_spi_t *spi_obj, // obj handler for SPI interface
    cyhal_gpio_t cs_pin, // which pin is served as chip select pin
    uint8_t reg, 
    uint8_t value
) {
    // Write: 2bytes {0,reg_addr[6:0],data[7:0]}
    uint8_t tx_buffer[2];
    uint8_t rx_buffer[2]; // Dummy buffer for receiving data
    tx_buffer[0] = reg & 0x7F; // MSB=0 for write operation
    tx_buffer[1] = value;

    // Pull cs_pin low to select the IMU
    cyhal_gpio_write(cs_pin, 0);

    // Perform SPI transfer
    cyhal_spi_transfer(spi_obj, tx_buffer, 2, rx_buffer, 2, 0xFF);
    // write_fill = 0xFF 
    // - When tx_buffer is NULL, this value is used as the "dummy byte/word" to send out to generate clocks to read data from the slave; 
    // - If tx_buffer is not NULL (like in this case now), this parameter is ignored.
    
    // Pull cs_pin high to deselect the IMU
    cyhal_gpio_write(cs_pin, 1);
}

/**
 * @brief Read a register from the IMU
 * @param reg 
 * @return uint8_t 
 */
uint8_t imu_read_reg(
    cyhal_spi_t *spi_obj, 
    cyhal_gpio_t cs_pin, 
    uint8_t reg
) {
    // Read: 2bytes {1,reg_addr[6:0],dummy_data[7:0]}
    uint8_t tx_buffer[2];
    uint8_t rx_buffer[2];
    tx_buffer[0] = reg | 0x80; // MSB=1 for read operation
    tx_buffer[1] = 0x00; // Dummy byte

    // Pull cs_pin low to select the IMU
    cyhal_gpio_write(cs_pin, 0);
    // Perform SPI transfer
    cyhal_spi_transfer(spi_obj, tx_buffer, 2, rx_buffer, 2, 0xFF);
    // write_fill = 0xFF
    // Pull cs_pin high to deselect the IMU
    cyhal_gpio_write(cs_pin, 1);

    return rx_buffer[1]; // The second byte contains the register value
}

/**
 * @brief Read multiple registers from the IMU
 * 
 * @param reg 
 * @param buffer 
 * @param length 
 */
void imu_read_registers(
    cyhal_spi_t *spi_obj, 
    cyhal_gpio_t cs_pin, 
    uint8_t reg, 
    uint8_t *buffer, 
    uint8_t length
) {
    // Read: 1byte {1,reg_addr[6:0]} + N(length) dummy bytes
    uint8_t tx_buffer[1+length];
    uint8_t rx_buffer[1+length];
    tx_buffer[0] = reg | 0x80; // MSB=1 for read operation

    // Pull cs_pin low to select the IMU
    cyhal_gpio_write(cs_pin, 0);

    // Perform SPI transfer
    cyhal_spi_transfer(spi_obj, tx_buffer, 1+length, rx_buffer, 1+length, 0xFF);
    // write_fill = 0xFF 
    // - When tx_buffer is NULL, this value is used as the "dummy byte/word" to send out to generate clocks to read data from the slave; 
    // - If tx_buffer is not NULL (like in this case now), this parameter is ignored.

    // Pull cs_pin high to deselect the IMU
    cyhal_gpio_write(cs_pin, 1);

    // Copy received data (skip the first byte) to buffer
    memcpy(buffer, &rx_buffer[1], length);
}

/**
 * @brief 
 * This function verifys the WHO_AM_I register and configures the IMU
 * to 104 Hz, ±2g, ±250 dps.
 * @param spi_obj 
 * @param cs_pin 
 * @return true 
 * @return false 
 */
bool imu_init(cyhal_spi_t *spi_obj, cyhal_gpio_t cs_pin){
    // Wait for 15mS after power-up
    cyhal_system_delay_ms(15);

    // Verify the WHO_AM_I register
    uint8_t who_am_i = imu_read_reg(spi_obj, cs_pin, IMU_REG_WHO_AM_I);
    if (who_am_i != 0x6A){
        return false;
    }

    // Reset the IMU: write 1 to SW_RESET bit in CTRL3_C register
    imu_write_reg(spi_obj, cs_pin, IMU_REG_CTRL3_C, 0x01);
    // Wait for the reset to complete
    do {
        cyhal_system_delay_ms(1);
    } while (imu_read_reg(spi_obj, cs_pin, IMU_REG_CTRL3_C) & 0x01);

    // Configure the IMU: 104 Hz, ±2g
    imu_write_reg(spi_obj, cs_pin, IMU_REG_CTRL1_XL, ODR_104HZ | FS_XL_2G);
    // Write to CTRL1_XL register to configure accelerometer
    // ODR_104HZ (defined in imu.h): the accelerometer will sample data at 104 Hz
    // - Increase ODR for lower latency, but also increases power consumption
    //
    // FS_XL_2G (defined in imu.h): the sensitivity of the accelerometer is set to ±2g
    // +2g ~ -2g is mapped to +32768 ~ -32768 (16-bit signed integer) in the output data
    // +1g = 16384

    return true;
}