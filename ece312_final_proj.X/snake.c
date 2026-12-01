/* 
 * File: snake.c
 * Author: Antony Feng, Komaldeep Taggar
 * CCID: zfeng8, ktaggar
 */

#include <stdlib.h>
#include "snake.h"
#include "lcd.h"

static uint8_t sx[MAX_LEN], sy[MAX_LEN]; 
static uint16_t len; //current length 
static uint8_t dir; // directions for the next move
static uint8_t last_dir; // direction of the last move
static uint8_t ax, ay; //apple cell
static uint16_t score;

// check if cell(x,y) on the snake
static uint8_t on_snake(uint8_t x, uint8_t y) {
    for (uint16_t i = 0; i < len; i++)
        if (sx[i] == x && sy[i] == y) return 1;
    return 0;
}


void place_apple(void){
    uint16_t c = rand() % MAX_LEN; // random starting cell, remainder is from 0-251 (always smaller))
    while (on_snake(c % GRID_W, c / GRID_W)) // continue to while until a snake and apple are not the same cell
        c = (c + 1) % MAX_LEN; // taken: try the next cell
    ax = c % GRID_W;
    ay = c / GRID_W;
    
}

// reset the snake game
void snake_reset(void) {
    len = 3;
    for (uint8_t i = 0; i < 3; i++) { // horizontal, heading right
        sx[i] = GRID_W / 2 - i;
        sy[i] = GRID_H / 2;
    }
    dir = DIR_RIGHT;
    last_dir = DIR_RIGHT;
    score = 0;
    place_apple();
}

// set direction of the snake but check
void snake_set_dir(uint8_t d) {
    if (d == DIR_NONE) {    // DIR_NONE means that the joystick is centred, so it keeps the old direction
        return;
    }
    
    // can't turn straight back into the snake itself (i.e. no 180 degree turns)
    if ((d == DIR_UP && last_dir == DIR_DOWN) || (d == DIR_DOWN  && last_dir == DIR_UP) || (d == DIR_LEFT  && last_dir == DIR_RIGHT) || (d == DIR_RIGHT && last_dir == DIR_LEFT)) {
        return;
    }
    dir = d;
}

uint8_t snake_step(void) {
    
    // check the head direction
    uint8_t nx = sx[0], ny = sy[0];
    if (dir == DIR_UP){
        ny--;
    }
    if (dir == DIR_DOWN){
        ny++;
    }
    if (dir == DIR_LEFT){
        nx--;
    }
    if(dir == DIR_RIGHT){
        nx++;
    }
    last_dir = dir;
    
    
    // check if snake hits a wall
    if (nx >= GRID_W || ny >= GRID_H) return STEP_DEAD;
    
    // check if snake hits an apple
    uint8_t ate = (nx == ax && ny == ay);
    if (ate) len++;
    
    // move the body, starting at the tail so the head gets the new position
     for (uint16_t i = len - 1; i > 0; i--) {
        sx[i] = sx[i - 1];
        sy[i] = sy[i - 1];
    }
    sx[0] = nx;
    sy[0] = ny;
    
    // check if snake hits itself, this check is done after the move so that the snake can move to where the tail was just at.
    for (uint16_t i = 1; i < len; i++)
        if (sx[i] == nx && sy[i] == ny) return STEP_DEAD;
    
    // update scoring
    if (ate) {
        score++;
        if (len >= MAX_LEN) return STEP_WIN;   // win condition
        place_apple();
        return STEP_ATE;
    }
    return STEP_OK;

}

void snake_draw(void) {
    for (uint16_t i = 0; i < len; i++) // snake = full 4x4 blocks
        lcd_fill_rect(sx[i] * CELL, sy[i] * CELL, CELL, CELL, 1);
    lcd_fill_rect(ax * CELL + 1, ay * CELL + 1, 2, 2, 1); // apple = small 2x2 dot
}

uint16_t snake_score(void) {
    return score;
}
