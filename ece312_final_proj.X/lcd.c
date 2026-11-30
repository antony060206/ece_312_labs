#define F_CPU 1000000UL

#include <avr/io.h>
#include <stdlib.h>
#include <util/delay.h>

#include "lcd.h"

static uint8_t fb[504];

static void spi_send(uint8_t cmd){
    SPDR = cmd;
    while(!(SPSR & (1 << SPIF))); 
}

static void lcd_cmd(uint8_t cmd){
    PORTB &= ~(1 << PB0); // Begin sending command
    PORTB &= ~(1 << PB2); // SCE low  = select LCD
    
    spi_send(cmd);
    
    PORTB |=  (1 << PB2); // SCE high deselect 
}

void lcd_init(void){
    DDRB |= (1 << PB0) | (1 << PB2) | (1 << PB3) | (1 << PB5); // D/C, SCE, MOSI, SCK all set to output
    DDRC |= (1 << PC3); // set reset command for the lcd as output
    PORTB |= (1 << PB2); // idle LCD not selected 
    
    // initialize SPCR 
    SPCR  = (1 << SPE) | (1 << MSTR); // spi enabled and selects Master SPI mode
    SPSR = 0; // no double speed
    
    //sends a reset pulse on start up 
    PORTC &= ~(1 << PC3);   // RST low
    _delay_ms(10);
    PORTC |=  (1 << PC3);   // RST high
    
    //initiation command for LCD
    lcd_cmd(0x21);   // extended instruction set
    lcd_cmd(0xBF);   // contrast
    lcd_cmd(0x04);   // temperature coefficient
    lcd_cmd(0x14);   // bias 1:48
    lcd_cmd(0x20);   // basic instruction set
    lcd_cmd(0x0C);   // normal display mode
    
    //lcd clear
    lcd_clear();
    
    //lcd flushes
    lcd_flush();
}

// set all array bytes elements in ATmega328P to zero
void lcd_clear(void) {
    for (uint16_t i = 0; i < 504; i++) fb[i] = 0;
}

// send fb to lcd 
void lcd_flush(void) {
    
    // initiate X and y address of the LCD RAM at 0
    lcd_cmd(0x80);                    
    lcd_cmd(0x40);     
    
    PORTB |=  (1 << PB0); // D/C high = data
    PORTB &= ~(1 << PB2); // select LCD
    
    // begin clearing all pixels on the lcd screen
    for (uint16_t i = 0; i < 504; i++) spi_send(fb[i]); 
    
    PORTB |=  (1 << PB2); // deselect LCD 
}

// BELOW are functions to use to update the FB array then which are used to change the LCD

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