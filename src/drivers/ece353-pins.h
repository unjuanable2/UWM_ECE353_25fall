 /**
 * @file ece353-pins.h
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-07-01
 * 
 * @copyright Copyright (c) 2025
 * 
 */
 #ifndef __ECE353_BSP_H__
 #define __ECE353_BSP_H__

/***************************************************************************/
/* LEDs                                                                    */
/***************************************************************************/
#define PIN_LED_BLUE  P8_0 // Active-low in schematics, active-high in code
#define PIN_LED_RED   P9_0
#define PIN_LED_GREEN P9_2

#define MASK_LED_BLUE  (1 << 0)
#define MASK_LED_RED   (1 << 0)
#define MASK_LED_GREEN (1 << 2) 
// |= MASK_LED_GREEN to ensure bit2 will be 1
// &= ~MASK_LED_GREEN to ensure bit2 will be 0

#define PORT_LED_BLUE  GPIO_PRT8
#define PORT_LED_RED   GPIO_PRT9
#define PORT_LED_GREEN GPIO_PRT9

/***************************************************************************/
/* Buttons                                                                 */
/***************************************************************************/
#define PIN_BUTTON_SW1 P6_3 // Active-low button
#define PIN_BUTTON_SW2 P6_4
#define PIN_BUTTON_SW3 P6_5

#define MASK_BUTTON_PIN_SW1 (1 << 3)
#define MASK_BUTTON_PIN_SW2 (1 << 4)  
#define MASK_BUTTON_PIN_SW3 (1 << 5)

#define PORT_BUTTON_SW1 GPIO_PRT6
#define PORT_BUTTON_SW2 GPIO_PRT6
#define PORT_BUTTON_SW3 GPIO_PRT6

/***************************************************************************/
/* LCD                                                                     */
/***************************************************************************/
#define PIN_LCD_DATA0  P2_0 // 8bits data bus
#define PIN_LCD_DATA1  P2_1
#define PIN_LCD_DATA2  P2_2
#define PIN_LCD_DATA3  P2_3
#define PIN_LCD_DATA4  P2_4
#define PIN_LCD_DATA5  P2_5
#define PIN_LCD_DATA6  P2_6
#define PIN_LCD_DATA7  P2_7

#define PIN_LCD_CSX     P1_0
#define PIN_LCD_DCX     P1_1
#define PIN_LCD_WRX     P1_2

#define MASK_LCD_CSX  (1 << 0)
#define MASK_LCD_DCX  (1 << 1)
#define MASK_LCD_WRX  (1 << 2)

#define PORT_LCD_DATA  GPIO_PRT2
#define PORT_LCD_CSX   GPIO_PRT1
#define PORT_LCD_DCX   GPIO_PRT1
#define PORT_LCD_WRX   GPIO_PRT1

/***************************************************************************/
/* BUZZER                                                                  */
/***************************************************************************/
#define PIN_BUZZER P6_2 // Active-high buzzer
#define PORT_BUZZER GPIO_PRT6
#define MASK_BUZZER (1 << 2)

/***************************************************************************/
/* Joystick                                                                */
/***************************************************************************/
#define PIN_ANALOG_JOY_X   P10_6
#define PIN_ANALOG_JOY_Y   P10_7

/***************************************************************************/
/* I2C                                                                     */
/***************************************************************************/
#define PIN_I2C_SDA P0_3
#define PIN_I2C_SCL P0_2

/***************************************************************************/
/* SPI                                                                     */
/***************************************************************************/
#define PIN_SPI_MOSI        P7_0
#define PIN_SPI_MISO        P7_1
#define PIN_SPI_SCLK        P7_2

// SPI - IMU
#define PIN_SPI_IMU_CS      P7_4

// SPI - EEPROM
#define PIN_SPI_EEPROM_CS   P7_3
#define PIN_IO_EEPROM_HOLD	P9_3
#define PIN_IO_EEPROM_WP	P9_4

/***************************************************************************/
/* IPC UART                                                                */
/***************************************************************************/
#define PIN_UART_EXT_RX P3_0
#define PIN_UART_EXT_TX P3_1


#endif
