/* 
 * File: buzzer.c
 * Name: Antony Feng, Komaldeep Taggar
 * CCID: zfeng8, ktaggar
 */

#define F_CPU 1000000UL
#include <avr/io.h>
#include <stdlib.h>
#include <util/delay.h>

#include "buzzer.h"

// initiate the buzzer with 16 bits due to pin configuration
void buzzer_init(void){
    DDRB |= (1 << PB1);  
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS10); // CTC mode, pre-scaling = 1
    OCR1A = 124;
}

void buzzer_on(void){
    TCCR1A = (1 << COM1A0); //Toggle OC1A on Compare Match.
}

void buzzer_off(void){
    TCCR1A = 0;
    PORTB &= ~(1 << PB1);
}

