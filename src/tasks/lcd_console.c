/**
 * @file lcd_console.c
 * @author Joe Krachey (jkrachey@wisc.edu)
 * @brief 
 * @version 0.1
 * @date 2025-08-20
 * 
 * @copyright Copyright (c) 2025
 * 
 */
 #include "lcd_console.h"

 #ifdef ECE353_FREERTOS

 /**
  * @brief Erases a line from the LCD console
  * 
  * @param x_offset 
  */
 static void lcd_console_erase_line(uint8_t x_offset, uint8_t line)
{
    uint16_t y_offset = line*LCD_CONSOLE_LINE_HEIGHT;
    lcd_draw_rectangle(
        x_offset, // x_start
        y_offset, // y_start
        320 - x_offset, // width
        LCD_CONSOLE_LINE_HEIGHT, // height
        bg_color_based_on_light_sensor, 
        false);
}

/**
 * @brief Draw a character to the LCD.  The character will only be displayed if it will be 
 * fully rendered on the screen.
 * 
 * @param x 
 * @param y 
 * @param c 
 * @param color_fg 
 * @param color_bg 
 * @return true 
 * @return false 
 */
 static bool lcd_console_draw_char(uint16_t *x, uint16_t y, char c, uint16_t color_fg, uint16_t color_bg)
{
    // Verify that the x pointer is not NULL
    if (x == NULL )
    {
        return false; // Invalid x offset
    }

    uint16_t char_index = c - Consolas_20ptFontInfo.start_char; // Calculate the index of the character in the font
    uint16_t bitmap_height = Consolas_20ptFontInfo.height;  // Get the bitmap height
    uint16_t bitmap_offset = Consolas_20ptDescriptors[char_index].offset; // Get the bitmap offset
    uint16_t bitmap_width = Consolas_20ptDescriptors[char_index].width; // Get the bitmap width
    uint8_t *bitmap = (uint8_t *)&Consolas_20ptBitmaps[bitmap_offset]; // Get the bitmap pointer

    // Check to see if the width of the charater bitmap plus the offset is greater than 320
    // 如果当前 x 坐标加上字符宽度超过屏幕边界，就直接返回 false
    if(*x + bitmap_width > 320)
    {
        task_console_printf("Character does not fit on the screen\n");
        return false; // Character does not fit on the screen
    }

    // Draw the image
    lcd_draw_image(
        *x, 
        y, 
        bitmap_width, 
        bitmap_height, 
        bitmap, 
        color_fg, 
        color_bg, 
        false);

    *x += bitmap_width; // Move the x offset for the next character

    return true;
}

bool lcd_console_draw_string(lcd_console_payload_t *payload, uint8_t line){
    if (payload == NULL || payload->message == NULL || payload->length == 0){
        return false; // Invalid payload
    }

    uint16_t x_offset = payload->x_offset;
    // Erase the line before drawing the new message
    lcd_console_erase_line(x_offset, line);
    // Draw each character in the string
    for(uint8_t i = 0; i < payload->length; i++){
        if(!lcd_console_draw_char(&x_offset, line*LCD_CONSOLE_LINE_HEIGHT, payload->message[i], LCD_COLOR_YELLOW, bg_color_based_on_light_sensor)){
            vPortFree(payload->message); // Free the message memory
            return false; // Failed to draw character
        }
    }
    vPortFree(payload->message); // Free the message memory
    return true;
}

#endif // ECE353_FREERTOS