#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>

#define SERVO_MIN 1000
#define SERVO_MAX 2000
#define SERVO_CENTER 1500

void servo_init(void);
void servo_pan(uint16_t pulse);
void servo_tilt(uint16_t pulse);

#endif
