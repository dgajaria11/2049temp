/*
 * peripherals.c
 *
 *  Created on: Jan 29, 2014
 *      Author: deemer
 */

#include "peripherals.h"

// Globals
tContext g_sContext;
volatile unsigned int  timerCount = 0;   // seconds elapsed (wraps at ~18 hrs)
volatile unsigned long utcTime    = 0;   // absolute UTC seconds; initialized in main
volatile unsigned char newSecond  = 0;   // set by ISR each second, cleared by main


void initLeds(void)
{
    P6SEL &= ~(BIT4|BIT3|BIT2|BIT1);
    P6DIR |=  (BIT4|BIT3|BIT2|BIT1);
    P6OUT &= ~(BIT4|BIT3|BIT2|BIT1);
}

void setLeds(unsigned char state)
{
    unsigned char mask = 0;
    P6OUT &= ~(BIT4|BIT3|BIT2|BIT1);
    if (state & BIT0) mask |= BIT4;
    if (state & BIT1) mask |= BIT3;
    if (state & BIT2) mask |= BIT1;
    if (state & BIT3) mask |= BIT2;
    P6OUT |= mask;
}


void BuzzerOn(void)
{
    P3SEL |= BIT5;
    P3DIR |= BIT5;
    TB0CTL   = (TBSSEL__ACLK|ID__1|MC__UP);
    TB0CTL  &= ~TBIE;
    TB0CCR0  = 128;
    TB0CCTL0 &= ~CCIE;
    TB0CCTL5  = OUTMOD_7;
    TB0CCTL5 &= ~CCIE;
    TB0CCR5   = TB0CCR0/2;
}

void BuzzerOnPitch(unsigned int period_ticks)
{
    P3SEL |= BIT5;
    P3DIR |= BIT5;
    TB0CTL   = (TBSSEL__ACLK | ID__1 | MC__UP);
    TB0CTL  &= ~TBIE;
    TB0CCR0   = period_ticks;
    TB0CCTL0 &= ~CCIE;
    TB0CCTL5  = OUTMOD_7;
    TB0CCTL5 &= ~CCIE;
    TB0CCR5   = TB0CCR0 / 2;
}

void BuzzerOff(void)
{
    TB0CCTL0 = 0;
    TB0CCTL5 = 0;
}


void configKeypad(void)
{
    P1SEL &= ~(BIT5|BIT4|BIT3|BIT2);
    P2SEL &= ~(BIT5|BIT4);
    P4SEL &= ~(BIT3);

    P2DIR |= (BIT5|BIT4);
    P1DIR |= BIT5;
    P2OUT |= (BIT5|BIT4);
    P1OUT |= BIT5;

    P1DIR &= ~(BIT2|BIT3|BIT4);
    P4DIR &= ~(BIT3);
    P4REN |= (BIT3);
    P1REN |= (BIT2|BIT3|BIT4);
    P4OUT |= (BIT3);
    P1OUT |= (BIT2|BIT3|BIT4);
}

unsigned char getKey(void)
{
    unsigned char ret_val = 0;

    P1OUT &= ~BIT5;
    P2OUT |= (BIT5|BIT4);
    if ((P4IN & BIT3)==0) ret_val = '1';
    if ((P1IN & BIT2)==0) ret_val = '4';
    if ((P1IN & BIT3)==0) ret_val = '7';
    if ((P1IN & BIT4)==0) ret_val = '*';
    P1OUT |= BIT5;

    P2OUT &= ~BIT4;
    if ((P4IN & BIT3)==0) ret_val = '2';
    if ((P1IN & BIT2)==0) ret_val = '5';
    if ((P1IN & BIT3)==0) ret_val = '8';
    if ((P1IN & BIT4)==0) ret_val = '0';
    P2OUT |= BIT4;

    P2OUT &= ~BIT5;
    if ((P4IN & BIT3)==0) ret_val = '3';
    if ((P1IN & BIT2)==0) ret_val = '6';
    if ((P1IN & BIT3)==0) ret_val = '9';
    if ((P1IN & BIT4)==0) ret_val = '#';
    P2OUT |= BIT5;

    return ret_val;
}


void configDisplay(void)
{
    P5SEL |= (BIT5|BIT4|BIT3|BIT2);
    Sharp96x96_Init();
    Graphics_initContext(&g_sContext, &g_sharp96x96LCD);
    Graphics_setForegroundColor(&g_sContext, ClrBlack);
    Graphics_setBackgroundColor(&g_sContext, ClrWhite);
    Graphics_setFont(&g_sContext, &g_sFontFixed6x8);
    Graphics_clearDisplay(&g_sContext);
    Graphics_flushBuffer(&g_sContext);
}


void initButtons(void)
{
    P1SEL &= ~(BIT1);
    P2SEL &= ~(BIT1|BIT2);
    P3SEL &= ~(BIT6);
    P7SEL &= ~(BIT0|BIT4);

    P1DIR &= ~(BIT1);
    P2DIR &= ~(BIT1|BIT2);
    P3DIR &= ~(BIT6);
    P7DIR &= ~(BIT0|BIT4);

    P1REN |= (BIT1);
    P2REN |= (BIT1|BIT2);
    P3REN |= (BIT6);
    P7REN |= (BIT0|BIT4);

    P1OUT |= (BIT1);
    P2OUT |= (BIT1|BIT2);
    P3OUT |= (BIT6);
    P7OUT |= (BIT0|BIT4);
}

unsigned char getButton(void)
{
    unsigned char retVal = 0;
    if ((P2IN & BIT2) == 0) retVal = 3;   // S3 P2.2
    if ((P3IN & BIT6) == 0) retVal = 2;   // S2 P3.6
    if ((P7IN & BIT0) == 0) retVal = 1;   // S1 P7.0
    if ((P7IN & BIT4) == 0) retVal = 4;   // S4 P7.4
    if ((P2IN & BIT1) == 0 && (P1IN & BIT1) == 0) retVal = 5; // both LP buttons
    return retVal;
}


/*
 * Timer A2: ACLK = 32768 Hz; CCR0 = 32767 → period = 32768 ticks = 1 second.
 */
void configTimerA2(void)
{
    TA2CTL   = TASSEL_1 | MC_1 | TACLR;
    TA2CCR0  = 32767;
    TA2CCTL0 = CCIE;
}

#pragma vector = TIMER2_A0_VECTOR
__interrupt void TIMER2_A0_ISR(void)
{
    timerCount++;
    utcTime++;
    newSecond = 1;
}


/*
 * Timer1 A0 ISR — used by LCD driver for VCOM toggle.
 */
#pragma vector=TIMER1_A0_VECTOR
__interrupt void TIMER1_A0_ISR(void)
{
    Sharp96x96_SendToggleVCOMCommand();
}


/*
 * configADC12 — enable ADC12 core and 1.5 V internal reference.
 *
 * On MSP430F5529, REFMSTR in REFCTL0 defaults to 1, which hands reference
 * control to the REF_A module and silently ignores ADC12REFON.  We must
 * enable the reference through REFCTL0 instead.
 */
void configADC12(void)
{
    while (REFCTL0 & REFGENBUSY);          // wait if reference is in transition
    REFCTL0 |= REFON;                      // enable 1.5 V reference via REF_A
                                           // (REFVSEL defaults to 00 = 1.5 V)
    __delay_cycles(200);                   // allow reference to settle (~17 us min)

    ADC12CTL0  = ADC12SHT0_8 | ADC12ON;   // ADC12 on; REF_A owns the reference
    ADC12CTL1  = ADC12SHP;                 // sample timer, single conversion
    ADC12CTL0 |= ADC12ENC;
}

/*
 * readADC12_temp — single conversion from internal temperature sensor (ch10).
 * Uses internal 1.5 V reference (VREF+).
 * Polls ADC12IFG (completion flag) rather than ADC12BUSY to avoid a race
 * where the conversion finishes before the BUSY poll loop starts.
 */
unsigned int readADC12_temp(void)
{
    ADC12CTL0  &= ~ADC12ENC;
    ADC12MCTL0  = ADC12SREF_1 | ADC12INCH_10;
    ADC12IFG    = 0;                       // clear any stale flag
    ADC12CTL0  |= ADC12ENC | ADC12SC;
    while (!(ADC12IFG & BIT0));            // wait for conversion complete
    return ADC12MEM0;
}

/*
 * readADC12_scroll — single conversion from scroll wheel channel.
 * Uses VCC/GND as reference (full 0-4095 range).
 */
unsigned int readADC12_scroll(void)
{
    ADC12CTL0 &= ~ADC12ENC;
    ADC12MCTL0  = ADC12SREF_0 | SCROLL_WHEEL_INCH;
    ADC12IFG    = 0;
    ADC12CTL0  |= ADC12ENC | ADC12SC;
    while (!(ADC12IFG & BIT0));
    return ADC12MEM0;
}
