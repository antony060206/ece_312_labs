/* 
 * File: seven_seg.c
 * Name: Antony Feng, Komaldeep Taggar
 * CCID: zfeng8, ktaggar
 */

//source file for the seven_segment display

#define F_CPU 1000000UL
#include <avr/io.h>
#include <stdlib.h>
#include <util/delay.h>

#include "seven_seg.h"

// segments pattern for 0-9   0   1     2    3    4   5    6    7    8    9
const uint8_t digits[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
uint8_t score; 

// initiate the seven segment display
void seven_seg_init(void){
    DDRD = 0xFF; // all output (PD0 - PD7))    
}

// shows the seven segments display
void seven_seg_show(uint8_t score) {      
    PORTD = digits[score % 10];           // ones digit, C = 0
    _delay_ms(5);
    PORTD = digits[score / 10] | 0x80;    // tens digit, C = 1 (PD7)
    _delay_ms(5);
}
