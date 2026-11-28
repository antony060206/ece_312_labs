/* 
 * File:   main.c
 * Author: zfeng8
 *
 * Created on November 28, 2026, 1:41 PM
 */

#define F_CPU = 1000000UL;

#include <stdlib.h>
#include <avr/io.h>
#include <util/delay.h>

#include "lcd.h"
#include "joystick.h"
#include "buzzer.h"
#include "seven_seg.h"
#include "snake.h"

void init(void){
    
    seven_seg_init();
    buzzer_init();
    joystick_init();
    lcd_init();
    
}

// start of main program
int main(void) {
    
    // initiate all modules
    init();
    
    //wait for user to hit joystick button to start / reset gam
    while(// waiting for game to start){
    
    }
    
    
    for(;;){
        // currently infinite loop
    }
}

