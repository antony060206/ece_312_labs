/* 
 * File:   lcd.c
 * Author: zfeng8, ktaggar
 *
 */

#define F_CPU 1000000UL

#include <avr/io.h>
#include <stdlib.h>
#include <util/delay.h>

#include "lcd.h"

static uint8_t fb[504];  // fb is a copy of the screen kept in RAM. Program draws on fb first and then sends it to the LCD. Screen is: 84 x 48 = 4032 pixels / 8 pixels per byte = 504 bytes.

// Make the SPI hardware send the 8 bits out on MOSI line, with a clock on SCK.
static void spi_send(uint8_t cmd){
    SPDR = cmd;
    while(!(SPSR & (1 << SPIF))); // SPIF = 1 when all 8 bits are sent. While loop keeps waiting while it is still 0, so wait until byte has been fully sent.
}

static void lcd_cmd(uint8_t cmd){
    PORTB &= ~(1 << PB0); // Begin sending command, set D/C to low. D/C low tells LCD that this byte is a command, D/C high = this byte is pixel data
    PORTB &= ~(1 << PB2); // SCE low  = select LCD, if SCE is high then LCD ignores the bus.
    
    spi_send(cmd); // Send the byte
    
    PORTB |=  (1 << PB2); // SCE high deselect 
}

void lcd_init(void){
    DDRB |= (1 << PB0) | (1 << PB2) | (1 << PB3) | (1 << PB5); // D/C, SCE, MOSI, SCK all set to output
    DDRC |= (1 << PC3); // set reset command for the lcd as output
    PORTB |= (1 << PB2); // Sets SCE high so the LCD starts not selected.
    // Buzzer pin (PB1) is not changed.
    
    // initialize SPCR 
    SPCR  = (1 << SPE) | (1 << MSTR); // spi enabled and selects Master SPI mode. SPE turns SPI on, and MSTR makes ATMega328p the master driving the clock.
    SPSR = 0; // no double speed
    
    //sends a reset pulse on start up, this puts the LCD chip in a known starting state
    PORTC &= ~(1 << PC3);   // RST low
    _delay_ms(10);
    PORTC |=  (1 << PC3);   // RST high
    
    //initiation command for LCD
    lcd_cmd(0x21);   // extended instruction set. Can change the contrast, bias, and etc.
    lcd_cmd(0xBF);   // Adjust constrast.
    lcd_cmd(0x04);   // temperature coefficient, stops contrast drifting as it warms up.
    lcd_cmd(0x14);   // Adjust bias 1:48, this affects how sharp the pixels look. 
    lcd_cmd(0x20);   // Switch back to basic instruction set
    lcd_cmd(0x0C);   // normal display mode (dark pixel = on)
    
    //lcd clear -> blanks the frame buffer
    lcd_clear();
    
    //lcd flushes -> Sends the updated frame buffer to the lcd, so the screen starts blank
    lcd_flush();
}

// set all array bytes elements in ATmega328P to zero by updating the values of the frame buffer
void lcd_clear(void) {
    for (uint16_t i = 0; i < 504; i++) fb[i] = 0;
}

// send fb (frame buffer) to lcd 
void lcd_flush(void) {
    
    // initiate X and y address of the LCD RAM at 0, so that the LCD writes the next byte at the top left corner
    lcd_cmd(0x80);                    
    lcd_cmd(0x40);     
    
    PORTB |=  (1 << PB0); // D/C high = sending pixel data
    PORTB &= ~(1 << PB2); // select LCD
    
    // begin clearing all pixels on the lcd screen
    for (uint16_t i = 0; i < 504; i++) spi_send(fb[i]); 
    
    PORTB |=  (1 << PB2); // deselect LCD 
}

// BELOW are functions to use to update the FB array then which are used to change the LCD

// LCD stores pixels as vertical strips of 8, where one byte is 8 pixels going down, and bit 0 at the top. 
void lcd_set_pixel(uint8_t x, uint8_t y, uint8_t on) {
    if (x >= 84 || y >= 48) return; // ignore anything off-screen
    uint16_t i = x + (y / 8) * 84; // find the byte: column x in bank y/8
    uint8_t bit = 1 << (y % 8); // find the bit inside it: row y%8
    if (on) fb[i] |= bit; // set that bit = dark
    else    fb[i] &= ~bit; // clear that bit = light
}


void lcd_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on) {
    for (uint8_t i = 0; i < w; i++) // every column of the box
        for (uint8_t j = 0; j < h; j++) // every row of the box
            lcd_set_pixel(x + i, y + j, on);
}

// 5x7 letters, one byte per column, bit 0 = top pixel
static const char letters[] = "AEGIMNOPRSTUVWY";
static const uint8_t font[15][5] = {
    {0x7E,0x11,0x11,0x11,0x7E}, // A
    {0x7F,0x49,0x49,0x49,0x41}, // E
    {0x3E,0x41,0x49,0x49,0x7A}, // G
    {0x00,0x41,0x7F,0x41,0x00}, // I
    {0x7F,0x02,0x0C,0x02,0x7F}, // M
    {0x7F,0x04,0x08,0x10,0x7F}, // N
    {0x3E,0x41,0x41,0x41,0x3E}, // O
    {0x7F,0x09,0x09,0x09,0x06}, // P
    {0x7F,0x09,0x19,0x29,0x46}, // R
    {0x46,0x49,0x49,0x49,0x31}, // S
    {0x01,0x01,0x7F,0x01,0x01}, // T
    {0x3F,0x40,0x40,0x40,0x3F}, // U
    {0x1F,0x20,0x40,0x20,0x1F}, // V
    {0x3F,0x40,0x38,0x40,0x3F}, // W
    {0x07,0x08,0x70,0x08,0x07}, // Y
};

void lcd_string(uint8_t x, uint8_t row, const char *s) {
    while (*s && x <= 78 && row < 6) {        // until end of text or out of room
        for (uint8_t k = 0; k < 15; k++)       // look up this letter
            if (letters[k] == *s)
                for (uint8_t i = 0; i < 5; i++)
                    fb[row * 84 + x + i] = font[k][i];   // copy its 5 columns
        x += 6;                                // next letter position
        s++;                                   // next character
    }
}
