/* 
 * File:   joystick.c
 * Name: Antony Feng, Komaldeep Taggar
 * CCID: zfeng8, ktaggar
 */
#define F_CPU 1000000UL

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <avr/io.h>
#include <util/delay.h>
#include "joystick.h"

#define ADC_VRX 0
#define ADC_VRY 1
#define DEADBAND 3 

static uint16_t x_center, y_center;

// initiate the ADC setting
void joystick_init(void){
   DDRC &= ~((1 << PC0) | (1 << PC1) | (1 << PC2)); // resets and set PC0, PC1 and PC2 to input 
   
   PORTC &= ~((1 << PC0) | (1 << PC1)); // no pull-ups on the analog pins
   PORTC |=  (1 << PC2); // pull-ups on the button
   
   DIDR0 |=  (1 << ADC1D) | (1 << ADC0D) ; // digital buffer off
   
   ADMUX = (1 << REFS0); // set AVCC reference  
   ADCSRA = (1 << ADEN) | (1 << ADPS1)|(1 << ADPS0);// set the ADC configuration and prescale to 8 (1000000/8 = 125khz) falls within 50-200 kHZ
}

// convert int to percentage from a range of: -100 to +100.
int16_t joystick_conversion(uint16_t pos, uint16_t centre)
{
    int16_t d = (int16_t)pos - (int16_t)centre; // Get how far the joystick is pushed
    int16_t pct;
    
    if (d >= 0) pct = ((int32_t)d * 100) / (1023 - centre); // Positive value pushes (above centre)
    else pct = ((int32_t)d * 100) / centre; // Negative value pushes (below centre)

    if (pct >  100) pct =  100; // Set the maximum bounds, and any value beyond the bound is set to the maximum tolerated value.
    if (pct < -100) pct = -100;
    if (pct > -DEADBAND && pct < DEADBAND) pct = 0; // Applies a deadband (i.e. anything with +- 2 becomes 0, to prevent any joystick drift from counting as movement).

    return pct;
}

//return the ADC value. It does this by selecting a channel, starting the conversion, waiting for it to finish and then returning the 10 bit result.
int16_t joystick_read(uint16_t channel){
    ADMUX = (ADMUX & 0xF0) | (channel & 0x0F); // begin
    ADCSRA |= (1 << ADSC); //start conversion
              
    while (ADCSRA & (1 << ADSC));   // check for conversion status 
    
    return ADC;
}

// calibrate the joystick center with 16 samples to find each axis's resting position, (joystick needs to be untouched when the board is powered up).
void joystick_calibrate(void)
{
    uint32_t sx = 0, sy = 0;
    for (uint8_t i = 0; i < 16; i++) {
        sx += joystick_read(ADC_VRX);
        sy += joystick_read(ADC_VRY);
        _delay_ms(2);
    }
    x_center = sx / 16;
    y_center = sy / 16;
}

// check for joystick push down
int joystick_pushdown(void) {
    return !(PINC & (1 << PC2));   // 1 = pressed
}

// main.c calls these 2 functions to get the percentage of the ADC. 
int16_t joystick_x(void) { return joystick_conversion(joystick_read(ADC_VRX), x_center); }
int16_t joystick_y(void) { return joystick_conversion(joystick_read(ADC_VRY), y_center); }
