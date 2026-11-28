#include "stm32f303x8.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "../drivers/clock.h"
#include "../drivers/time.h"
#include "../drivers/uart.h"
#include "../drivers/dac.h"
#include "../drivers/comp.h"
#include "../../chat/chat.h"
#include "../../chat/framing.h"

static void system_init(void) {
    // PB3 is set on bits 6-7 
    GPIOB->MODER &= ~(3u << 6);   // set bits 6-7 to 00 (input/reset state)
    GPIOB->MODER |= (1u << 6);    // set bits 6-7 to 01 (output)
    GPIOB->OTYPER &= ~(1u << 3);  // set to push-pull
    GPIOB->OSPEEDR &= ~(3u << 6); // set to longest rise/fall time 

    SysTick_Config(SystemCoreClock / 1000u);
}

    static void send_framed(const uint8_t *p, size_t n) {
        uint8_t wire[16];
        size_t wlen = 0;
        if (frame_encode(p, n, wire, sizeof(wire), &wlen) == 0) {
            for (size_t i = 0; i < wlen; i++) uart1_write_byte(wire[i]);
        }
}

int main(void) {
    clock_init();
    system_init(); 
    uart_init();
    dac_init();
    delay(5); // let DAC settle
    comp_init();

// main loop
    while (true) {
        const uint8_t u = 'U';                 // 0x55
        send_framed(&u, 1);                    // on the wire: 02 55 00
        delay(20);                             // gap so the scope can trigger on each frame
    }
}
