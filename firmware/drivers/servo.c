#include "stm32f303x8.h"
#include "servo.h"

/* keep within the 1000us-2000us range */
static uint16_t clamp_servo(uint16_t pulse) {
    if(pulse < SERVO_MIN) return SERVO_MIN;
    if(pulse > SERVO_MAX) return SERVO_MAX;
    return pulse;
}

void servo_init(void) {
    /* PA8 */
    GPIOA->MODER &= ~(3u << 16);    // clear bits 16-17 (MODER8) 
    GPIOA->MODER |= (2u << 16);     // set bits 16-17 to 10 (alternate function)
    GPIOA->AFR[1] &= ~(0xFu << 0); // clear alternate function
    GPIOA->AFR[1] |= (6u << 0);     // alt function 6 (TIM1_CH1)
    GPIOA->OTYPER &= ~(1u << 8);    // push-pull
    GPIOA->PUPDR &= ~(3u << 16);    // no pulldowns
                                  
    /* PA11 */
    GPIOA->MODER &= ~(3u << 22);    // clear bits 22-23 (MODER11)
    GPIOA->MODER |= (2u << 22);     // set to alt function 
    GPIOA->AFR[1] &= ~(0xFu << 12); // clear alternate function
    GPIOA->AFR[1] |= (11u << 12);   // alt function 11 (TIM1_CH4)
    GPIOA->OTYPER &= ~(1u << 11);   // push-pull
    GPIOA->PUPDR &= ~(3u << 22);    // no pullup, pulldown 

    // clear and disable TIM1
    TIM1->CR1 = 0;
    TIM1->CCER = 0;
    
    // 64 MHz / (63 + 1) = 1 MHz. One count = 1us
    TIM1->PSC = 63;
    TIM1->ARR = 19999; // 20000us = 50Hz

    // default
    TIM1->CCR1 = SERVO_CENTER;
    TIM1->CCR4 = SERVO_CENTER; 

    // enable compare preload
    TIM1->CCMR1 &= ~(TIM_CCMR1_OC1M);
    TIM1->CCMR1 |= (6u << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;

    TIM1->CCMR2 &= ~(TIM_CCMR2_OC4M);
    TIM1->CCMR2 |= (6u << TIM_CCMR2_OC4M_Pos) | TIM_CCMR2_OC4PE;

    TIM1->CR1 |= TIM_CR1_ARPE; // auto-reload preload
    TIM1->EGR = TIM_EGR_UG;    // load prescaler and preload values

    TIM1->CCER |= TIM_CCER_CC1E | TIM_CCER_CC4E; // enable
    TIM1->BDTR |= TIM_BDTR_MOE;                  // TIM1 requires MOE since its an advanced timer
    TIM1->CR1 |= TIM_CR1_CEN;                    // start counter
}

void servo_pan(uint16_t pulse) {
    TIM1->CCR1 = clamp_servo(pulse);
}

void servo_tilt(uint16_t pulse) {
    TIM1->CCR4 = clamp_servo(pulse);
}


