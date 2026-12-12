#include "stm32f303x8.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "../drivers/clock.h"
#include "../drivers/time.h"
#include "../drivers/uart.h"
#include "../drivers/dac.h"
#include "../drivers/comp.h"
#include "../drivers/adc.h"
#include "../drivers/servo.h"
#include "../../chat/chat.h"
#include "../../chat/framing.h"


#define PAN_MIN 1000
#define PAN_MAX 2000
#define JOYSTICK_CENTER 2048
#define JOYSTICK_DEADZONE 150
#define POSITION_SCALE 256

static void system_init(void) {
    // PB3 is set on bits 6-7 
    GPIOB->MODER &= ~(3u << 6);   // set bits 6-7 to 00 (input/reset state)
    GPIOB->MODER |= (1u << 6);    // set bits 6-7 to 01 (output)
    GPIOB->OTYPER &= ~(1u << 3);  // set to push-pull
    GPIOB->OSPEEDR &= ~(3u << 6); // set to longest rise/fall time 

    SysTick_Config(SystemCoreClock / 1000u);
}

static void send_framed(const uint8_t *p, size_t n) {
    uint8_t wire[104];
    size_t wlen = 0;
    if (frame_encode(p, n, wire, sizeof(wire), &wlen) == 0) {
        for (size_t i = 0; i < wlen; i++) uart1_write_byte(wire[i]);
    }
}

// At full joystick deflection, change pulse width by approximately
// 5 µs every 20 ms: about 250 µs per second.
#define MAX_STEP_US 5

static int32_t joystick_step(uint16_t reading) {
    int32_t deflection = (int32_t)reading - JOYSTICK_CENTER;

    if (deflection > -JOYSTICK_DEADZONE &&
        deflection < JOYSTICK_DEADZONE) {
        return 0;
    }

    if (deflection > 0) {
        deflection -= JOYSTICK_DEADZONE;
    } else {
        deflection += JOYSTICK_DEADZONE;
    }

    // Return a fractional step in 1/256 µs units.
    return (deflection * MAX_STEP_US * POSITION_SCALE) /
           (JOYSTICK_CENTER - JOYSTICK_DEADZONE);
}

static int32_t limit_position(int32_t position) {
    if (position < SERVO_MIN * POSITION_SCALE)
        return SERVO_MIN * POSITION_SCALE;
    if (position > SERVO_MAX * POSITION_SCALE)
        return SERVO_MAX * POSITION_SCALE;
    return position;
}

static int32_t limit_pan(int32_t position) {
    if (position < PAN_MIN * POSITION_SCALE)
        return PAN_MIN * POSITION_SCALE;
    if (position > PAN_MAX * POSITION_SCALE)
        return PAN_MAX * POSITION_SCALE;
    return position;
}

int main(void) {
    clock_init();
    system_init(); 
    uart_init();
    dac_init();
    delay(5); // let DAC settle
    comp_init();
    adc_init();
    servo_init();
    // servo_tilt(1100);

    int32_t pan_position = SERVO_CENTER * POSITION_SCALE;
    int32_t tilt_position = SERVO_CENTER * POSITION_SCALE;
    uint32_t last_joystick_ms = millis();

uint32_t last_send = millis();
uint32_t last_beacon_ms = millis();

while (true) {
    chat_poll();

    // send a beacon every second 
    if ((uint32_t)(millis() - last_beacon_ms) >= 1000u) {
        last_beacon_ms = millis();
        chat_send_beacon();
    }

    // update joystick-controlled servos every 20 ms.
    if ((uint32_t)(millis() - last_joystick_ms) >= 20u) {
        last_joystick_ms = millis();

        uint16_t x = adc_read_channel(1);
        uint16_t y = adc_read_channel(2);

        pan_position = limit_pan(pan_position + joystick_step(y));
        tilt_position = limit_position(tilt_position + joystick_step(x));

        servo_pan((uint16_t)(pan_position / POSITION_SCALE));
        servo_tilt((uint16_t)(tilt_position / POSITION_SCALE));
    }
}
    
}
