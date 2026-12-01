/* 
 * File: main.c
 * Author: Antony Feng, Komaldeep Taggar
 * CCID: zfeng8, ktaggar
 * Created on November 28, 2026, 1:41 PM
 */

#define F_CPU 1000000UL

#include <stdlib.h>
#include <avr/io.h>
#include <string.h>
#include <util/delay.h>

#include "lcd.h"
#include "joystick.h"
#include "buzzer.h"
#include "seven_seg.h"
#include "snake.h"

#define SPEED 100 // game moves every 10 loops (~100 ms)
#define BEEP_LOOPS 50 // ~0.5s per beep

// Define numbers as states for readability
#define STATE_WAIT 0 // "Press to Start"
#define STATE_PLAY 1
#define STATE_OVER 2 // game over state or you win

void init(void){
    
    seven_seg_init();
    buzzer_init();
    joystick_init();
    joystick_calibrate();  
    lcd_init();
    
}

// takes the joy_stick and converts it to direction
uint8_t read_dir(void) {
    int16_t jx = joystick_x(); // Read x axis
    int16_t jy = joystick_y(); // Read y axis
    
    // Must push the joystick more then halfway in each direction, so light touches, jitters, and joystick drift dont count.
    // Left and right are checked first so if diagonal pushed on joystick then the snake goes left or right
    if (jy < -50) return DIR_LEFT; // defined in snake.h
    if (jy >  50) return DIR_RIGHT;
    if (jx >  50) return DIR_UP;
    if (jx < -50) return DIR_DOWN;
    return DIR_NONE;
}

// show a 2 line message in the center of the screen
void show_message(const char *line1, const char *line2){
    lcd_clear(); // Clear buffer
    lcd_string((84 - 6 * strlen(line1)) / 2, 2, line1);
    lcd_string((84 - 6 * strlen(line2)) / 2, 3, line2);
    lcd_flush();
}


// start of main program
int main(void) {
    init();
    
    uint8_t state = STATE_WAIT; // Which state we are in the game
    uint8_t  loops = 0; // Count passes until next snake move
    uint8_t  beep_left = 0; // Count passes until the beep stops
    uint8_t  was_pressed = 0; // Remembers the button state from last time
    uint16_t seed = 0; // Counter used to make random numbers
    
    show_message("PRESS TO", "START");
    
    // begins the loop
    for(;;){
        seven_seg_show(snake_score() % 100);
    
    // beep timing
    if (beep_left > 0 && --beep_left == 0) buzzer_off();
    
    // button: start or restart, once per press
    uint8_t pressed = joystick_pushdown();
    if (pressed && !was_pressed && state != STATE_PLAY) { // Check if pressed currently, and was not pressed before AND NOT CURRENT PLAYING THE GAME
        if (state == STATE_WAIT) srand(seed);   // random apples each game
        snake_reset();
        state = STATE_PLAY;
        loops = 0;
    }
    was_pressed = pressed;
    
    // generate  a random seed for a difference apple position
    if (state == STATE_WAIT) {
            seed++; // counts until the first press
            continue;
    }
    
    if (state == STATE_PLAY) {
            snake_set_dir(read_dir());// check stick every loop

            if (++loops >= SPEED) {
                loops = 0;
                uint8_t r = snake_step();

                if (r == STEP_ATE) {
                    buzzer_on();
                    beep_left = BEEP_LOOPS;
                }

                if (r == STEP_DEAD) {
                    show_message("GAME OVER", "");
                    state = STATE_OVER;
                } else if (r == STEP_WIN) {
                    show_message("YOU WIN", "");
                    state = STATE_OVER; // In STATE_OVER nothing else happens, loop keeps running so press down on joystick to start new game.
                } else {
                    lcd_clear();
                    snake_draw();
                    lcd_flush();
                }
            }
        }
    }
}
