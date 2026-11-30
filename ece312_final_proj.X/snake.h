/* 
 * File:   snake.h
 * Author: zfeng8
 *
 * Created on November 28, 2026, 2:42 PM
 */

#ifndef SNAKE_H
#define	SNAKE_H

#include <stdint.h>

#define CELL 4 //pixels per cell
#define GRID_W 21 // 84 / 4
#define GRID_H 12 //48 / 4
#define MAX_LEN (GRID_W * GRID_H) // 252 cells


// directions 
#define DIR_NONE 0
#define DIR_UP 1
#define DIR_DOWN 2
#define DIR_LEFT 3
#define DIR_RIGHT 4

// results of snake_step()
#define STEP_OK 0
#define STEP_ATE 1
#define STEP_DEAD 2
#define STEP_WIN 4

void snake_reset(void); // length of 3 snake 
void snake_set_dir(uint8_t dir); // ignore DIR_NONE and reversing into itself
uint8_t snake_step(void); //move one cell, returns STEP
void snake_draw(void); //draw snake + apple into the LCD buffer
uint16_t snake_score(void); // apples eaten

#endif	/* SNAKE_H */

