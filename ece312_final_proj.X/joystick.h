/* 
 * File:   joystick.h
 * Author: zfeng8
 *
 * Created on November 28, 2026, 1:44 PM
 */

#ifndef JOYSTICK_H
#define	JOYSTICK_H

void joystick_init(void);

int16_t joystick_conversion(uint16_t pos, uint16_t centre);
int16_t joystick_read(uint16_t channel);
void joystick_calibrate(void);
int joystick_pushdown(void);

int16_t joystick_x(void);
int16_t joystick_y(void);

#endif	/* JOYSTICK_H */