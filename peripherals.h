/*
 * peripherals.h
 *
 *  Created on: Jan 29, 2014
 *      Author:  ndemarinis
 *  Update on: 9 Jan 2019, 22 Aug 2018 -- smj
 */

#ifndef PERIPHERALS_H_
#define PERIPHERALS_H_

#include <msp430.h>
#include <stdint.h>
#include "grlib.h"

#include "LcdDriver/Sharp96x96.h"
#include "LcdDriver/HAL_MSP_EXP430FR5529_Sharp96x96.h"

// TODO: verify from lab board schematic which ADC channel the scroll wheel uses
#define SCROLL_WHEEL_INCH  ADC12INCH_0   // P6.0 = A0; change if schematic differs

// Globals
extern tContext g_sContext;

// LED control
void initLeds(void);
void setLeds(unsigned char state);

// Display
void configDisplay(void);

// Buzzer
void BuzzerOn(void);
void BuzzerOnPitch(unsigned int period_ticks);
void BuzzerOff(void);

// Keypad
void configKeypad(void);
unsigned char getKey(void);

// Lab board buttons (S1–S4) and LaunchPad buttons
void initButtons(void);
unsigned char getButton(void);

// Timer A2 — 5 ms ticks; ISR also tracks UTC seconds
extern volatile unsigned int  timerCount;
extern volatile unsigned long utcTime;
extern volatile unsigned char newSecond;
void configTimerA2(void);

// ADC12 — internal temperature sensor and scroll wheel
void configADC12(void);
unsigned int readADC12_temp(void);
unsigned int readADC12_scroll(void);

#endif /* PERIPHERALS_H_ */
