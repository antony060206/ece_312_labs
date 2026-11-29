#define F_CPU 1000000UL

#include <avr/io.h>
#include <stdlib.h>
#include <util/delay.h>

#include "lcd.h"

static uint8_t fb[504];

void lcd_init(void){
    DDRB |= (1 << PB0) | (1 << PB2) | (1 << PB3) | (1 << PB5); // D/C, SCE, MOSI, SCK
}