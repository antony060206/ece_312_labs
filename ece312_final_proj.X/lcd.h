/* 
 * File:   lcd.h
 * Author: zfeng8
 *
 * Created on November 28, 2026, 1:44 PM
 */

#ifndef LCD_H
#define	LCD_H
#include <stdint.h>
// lcd.h
void lcd_init(void);
void lcd_clear(void);
void lcd_set_pixel(uint8_t x, uint8_t y, uint8_t on);
void lcd_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on);
void lcd_string(uint8_t x, uint8_t row, const char *s); 
void lcd_flush(void);

#endif	/* LCD_H */

