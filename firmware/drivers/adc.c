#include "stm32f303x8.h"
#include "adc.h"
#include "time.h"

void adc_init(void) {
    /* PA0 */
    GPIOA->MODER |= (3u << 0);  // analog mode
    GPIOA->PUPDR &= ~(3u << 0); // no pull-up, pull-down 
     /* PA1 */
    GPIOA->MODER |= (3u << 2);  // analog mode
    GPIOA->PUPDR &= ~(3u << 2); // no pull-up, pull-down 
    
    /* ADC clock = HCLK / 4 = 16 MHz */
    ADC12_COMMON->CCR &= ~ADC12_CCR_CKMODE; // clear
    ADC12_COMMON->CCR |= ADC12_CCR_CKMODE;  // set to 11 (HCLK/4)
                                            
    /* voltage regulator */
    ADC1->CR &= ~ADC_CR_ADVREGEN;  // intermediate mode, required to enable
    ADC1->CR |= ADC_CR_ADVREGEN_0; // enable
    delay(1); // give regulator time to start 
    
    /* ADC calibration */
    ADC1->CR &= ~ADC_CR_ADCALDIF;     // launch in single-ended input mode
                                      // ADC measures joystick voltage relative to ground
    ADC1->CR |= ADC_CR_ADCAL;         // start calibration
    while(ADC1->CR & ADC_CR_ADCAL) {} // wait until done
    delay(1); // leave time between calibration and enabling

    /* ADC defaults
     * 12-bit, right-aligned, single-conversion, software trigger, DMA disabled */
    ADC1->CFGR = 0;

    /* ADC channel sample time 61.5 ADC clock cycles */
    ADC1->SMPR1 &= ~ADC_SMPR1_SMP1;
    ADC1->SMPR1 |= (5u << ADC_SMPR1_SMP1_Pos);
    ADC1->SMPR1 &= ~ADC_SMPR1_SMP2;
    ADC1->SMPR1 |= (5u << ADC_SMPR1_SMP2_Pos);

    ADC1->ISR = ADC_ISR_ADRDY; // clear ready flag
    ADC1->CR |= ADC_CR_ADEN;     // enable ADC
    while(!(ADC1->ISR & ADC_ISR_ADRDY)) {} // wait until ready
}

uint16_t adc_read_channel(uint8_t channel) {
    if(channel != 1u && channel != 2u) {
        return 0;
    }

    /* One conversion sequence, choose either channel 1 or 2
     * Call only when previous conversion is completed */
    ADC1->SQR1 = (uint32_t)channel << ADC_SQR1_SQ1_Pos;

    ADC1->CR |= ADC_CR_ADSTART;          // start conversion
    while(!(ADC1->ISR & ADC_ISR_EOC)) {} // wait until finished

    return (uint16_t)ADC1->DR;           // clear EOC by reading DR
}
