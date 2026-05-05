/************** ECE2049 Lab 3 -- Time & Temperature Display ****************/
/**************              D Term 2026                   ****************/
/***************************************************************************/

#include <msp430.h>
#include "peripherals.h"

// TODO: Set your birth month (1-12) and day (1-31)
#define BIRTH_MONTH  1
#define BIRTH_DAY    1

// TLV calibration constants for MSP430F5529, 1.5 V reference
#define CAL_ADC_15T30  (*((unsigned int *)0x1A1A))
#define CAL_ADC_15T85  (*((unsigned int *)0x1A1C))

// Number of temperature samples for moving average
#define NUM_TEMP_SAMPLES 36

// Days in each month (non-leap year)
static const unsigned char daysInMonth[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
static const char * const monthNames[12]   = {"JAN","FEB","MAR","APR","MAY","JUN",
                                               "JUL","AUG","SEP","OCT","NOV","DEC"};

// Temperature moving-average array
static float tempSamples[NUM_TEMP_SAMPLES];
static float avgTempC = 25.0f;

// Function prototypes
static unsigned long dateToSeconds(unsigned char month, unsigned char day,
                                   unsigned char hour, unsigned char min,
                                   unsigned char sec);
static float        adcToTempC(unsigned int adc);
static void         updateAvgTemp(void);
static void         secondsToFields(unsigned long t,
                                    unsigned char *month, unsigned char *day,
                                    unsigned char *hour, unsigned char *min,
                                    unsigned char *sec);

// Four individual cycling-display functions (one per 3-second screen)
static void showDate(unsigned long inTime);
static void showClock(unsigned long inTime);
static void buildTempStr(float val, char unit, char *buf);
static void showTempC(float avgC);
static void showTempF(float avgC);

// Pre-lab combined display functions (show date+time or C+F together)
void displayTime(long unsigned int inTime);
void displayTemp(float inAvgTempC);

static void renderEditScreen(unsigned char field, unsigned char month,
                             unsigned char day, unsigned char hour,
                             unsigned char minute, unsigned char second);


void main(void)
{
    unsigned char i;

    // Edit-mode state
    unsigned char editMode  = 0;
    unsigned char editField = 0;   // 0=month 1=day 2=hour 3=min 4=sec

    // Fields being edited
    unsigned char eMonth = 1, eDay = 1, eHour = 0, eMin = 0, eSec = 0;

    // Display-mode state
    unsigned char displayScreen = 0;   // 0=date 1=time 2=tempC 3=tempF
    unsigned long screenStartSec = 0;  // utcTime when current screen started

    // LaunchPad button edge detection (active-low, pull-up)
    unsigned char prevLeft  = 1;
    unsigned char prevRight = 1;

    // Button state and scroll-wheel read value
    unsigned char curLeft, curRight;
    unsigned char maxDay, mx;
    unsigned int  sv;
    unsigned char newVal;  // computed field value from scroll wheel

    // Only redraw when content changes; start with 1 to draw first frame
    unsigned char needsRedraw = 1;

    WDTCTL = WDTPW | WDTHOLD;

    initLeds();
    configDisplay();
    configKeypad();
    initButtons();
    configADC12();
    configTimerA2();
    __bis_SR_register(GIE);

    // Initialize temperature array with a room-temperature estimate
    for (i = 0; i < NUM_TEMP_SAMPLES; i++)
        tempSamples[i] = 25.0f;

    // Set UTC clock to birth date (midnight)
    utcTime = dateToSeconds(BIRTH_MONTH, BIRTH_DAY, 0, 0, 0);

    screenStartSec = utcTime;

    while (1)
    {
        // --- Process one-second tick ---
        if (newSecond)
        {
            newSecond = 0;
            updateAvgTemp();

            // Advance display screen every 3 seconds
            if (!editMode && (utcTime - screenStartSec) >= 3)
            {
                screenStartSec = utcTime;
                displayScreen  = (displayScreen + 1) % 4;
            }
            needsRedraw = 1;  // time/temp changed
        }

        // --- Read LaunchPad buttons (active-low) ---
        curLeft  = (P2IN & BIT1) ? 0 : 1;  // 1 = pressed
        curRight = (P1IN & BIT1) ? 0 : 1;

        // Left button falling edge -> enter or advance edit field
        if (curLeft && !prevLeft)
        {
            if (!editMode)
            {
                editMode  = 1;
                editField = 0;
                secondsToFields(utcTime, &eMonth, &eDay, &eHour, &eMin, &eSec);
            }
            else
            {
                editField = (editField + 1) % 5;
            }
            needsRedraw = 1;
        }

        // Right button falling edge -> accept edits, return to display mode
        if (curRight && !prevRight)
        {
            if (editMode)
            {
                // Clamp day to valid range for the selected month
                maxDay = daysInMonth[eMonth - 1];
                if (eDay > maxDay) eDay = maxDay;

                utcTime        = dateToSeconds(eMonth, eDay, eHour, eMin, eSec);
                screenStartSec = utcTime;
                editMode       = 0;
                needsRedraw    = 1;
            }
        }

        prevLeft  = curLeft;
        prevRight = curRight;

        // --- Scroll wheel (edit mode only) ---
        // Compare computed field value (not raw ADC) so ADC noise never
        // triggers a redraw — the integer must actually change.
        if (editMode)
        {
            sv = readADC12_scroll();  // 0-4095

            switch (editField)
            {
                case 0:
                    newVal = (unsigned char)(1 + (unsigned long)sv * 12 / 4096);
                    if (newVal > 12) newVal = 12;
                    if (newVal != eMonth) { eMonth = newVal; needsRedraw = 1; }
                    break;
                case 1:
                    mx     = daysInMonth[eMonth - 1];
                    newVal = (unsigned char)(1 + (unsigned long)sv * mx / 4096);
                    if (newVal > mx) newVal = mx;
                    if (newVal != eDay) { eDay = newVal; needsRedraw = 1; }
                    break;
                case 2:
                    newVal = (unsigned char)((unsigned long)sv * 24 / 4096);
                    if (newVal > 23) newVal = 23;
                    if (newVal != eHour) { eHour = newVal; needsRedraw = 1; }
                    break;
                case 3:
                    newVal = (unsigned char)((unsigned long)sv * 60 / 4096);
                    if (newVal > 59) newVal = 59;
                    if (newVal != eMin) { eMin = newVal; needsRedraw = 1; }
                    break;
                case 4:
                    newVal = (unsigned char)((unsigned long)sv * 60 / 4096);
                    if (newVal > 59) newVal = 59;
                    if (newVal != eSec) { eSec = newVal; needsRedraw = 1; }
                    break;
            }
        }

        // --- Render only when something changed ---
        if (needsRedraw)
        {
            needsRedraw = 0;
            if (editMode)
            {
                renderEditScreen(editField, eMonth, eDay, eHour, eMin, eSec);
            }
            else
            {
                switch (displayScreen)
                {
                    case 0: showDate(utcTime);   break;  // "APR 29"
                    case 1: showClock(utcTime);  break;  // "10:02:49"
                    case 2: showTempC(avgTempC); break;  // "24.7 C"
                    case 3: showTempF(avgTempC); break;  // "72.3 F"
                }
            }
        }
    }
}


// Convert UTC seconds → month/day/HH:MM:SS fields
static void secondsToFields(unsigned long t,
                             unsigned char *month, unsigned char *day,
                             unsigned char *hour,  unsigned char *min,
                             unsigned char *sec)
{
    unsigned long days;
    unsigned char m;

    *sec   = (unsigned char)(t % 60);
    t     /= 60;
    *min   = (unsigned char)(t % 60);
    t     /= 60;
    *hour  = (unsigned char)(t % 24);
    days   = t / 24;

    for (m = 0; m < 12; m++)
    {
        if (days < daysInMonth[m]) break;
        days -= daysInMonth[m];
    }
    *month = m + 1;
    *day   = (unsigned char)(days + 1);
}


// Compute absolute UTC seconds from calendar fields
static unsigned long dateToSeconds(unsigned char month, unsigned char day,
                                   unsigned char hour, unsigned char min,
                                   unsigned char sec)
{
    unsigned long total = 0;
    unsigned char m;
    for (m = 0; m < (month - 1); m++)
        total += daysInMonth[m];
    total += (day - 1);
    total *= 24;
    total += hour;
    total *= 60;
    total += min;
    total *= 60;
    total += sec;
    return total;
}


// Convert raw ADC12 reading to degrees Celsius using TLV calibration
static float adcToTempC(unsigned int adc)
{
    return (float)((int)adc - (int)CAL_ADC_15T30)
           * (85.0f - 30.0f)
           / (float)((int)CAL_ADC_15T85 - (int)CAL_ADC_15T30)
           + 30.0f;
}


// Read one temperature sample and update circular moving average
static void updateAvgTemp(void)
{
    unsigned char idx;
    float sum;
    unsigned char i;

    idx = (unsigned char)(utcTime % NUM_TEMP_SAMPLES);
    tempSamples[idx] = adcToTempC(readADC12_temp());

    sum = 0.0f;
    for (i = 0; i < NUM_TEMP_SAMPLES; i++)
        sum += tempSamples[i];
    avgTempC = sum / NUM_TEMP_SAMPLES;
}


// ---------------------------------------------------------------------------
// Individual 3-second cycling screens
// ---------------------------------------------------------------------------

// Screen 0: show date only — "MMM DD"
static void showDate(unsigned long inTime)
{
    unsigned char month, day, hour, minute, second;
    char line[8];

    secondsToFields(inTime, &month, &day, &hour, &minute, &second);
    line[0] = monthNames[month - 1][0];
    line[1] = monthNames[month - 1][1];
    line[2] = monthNames[month - 1][2];
    line[3] = ' ';
    line[4] = '0' + day / 10;
    line[5] = '0' + day % 10;
    line[6] = '\0';

    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, "Date",
                                AUTO_STRING_LENGTH, 48, 28, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, line,
                                AUTO_STRING_LENGTH, 48, 48, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}

// Screen 1: show time only — "HH:MM:SS"
static void showClock(unsigned long inTime)
{
    unsigned char month, day, hour, minute, second;
    char line[10];
    unsigned char i = 0;

    secondsToFields(inTime, &month, &day, &hour, &minute, &second);
    line[i++] = '0' + hour   / 10;
    line[i++] = '0' + hour   % 10;
    line[i++] = ':';
    line[i++] = '0' + minute / 10;
    line[i++] = '0' + minute % 10;
    line[i++] = ':';
    line[i++] = '0' + second / 10;
    line[i++] = '0' + second % 10;
    line[i]   = '\0';

    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, "Time",
                                AUTO_STRING_LENGTH, 48, 28, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, line,
                                AUTO_STRING_LENGTH, 48, 48, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}

// Helper: build "[-]ddd.f X" into buf (buf must be >= 10 bytes), X = 'C' or 'F'
static void buildTempStr(float val, char unit, char *buf)
{
    int whole, frac;
    unsigned char i = 0;

    if (val < 0.0f) {
        buf[i++] = '-';
        val = -val;
    }
    whole = (int)val;
    frac  = (int)((val - (float)whole) * 10.0f);
    if (frac < 0) frac = 0;   // guard against floating-point rounding

    if (whole >= 100) buf[i++] = '0' + whole / 100;
    if (whole >=  10) buf[i++] = '0' + (whole / 10) % 10;
    buf[i++] = '0' + whole % 10;
    buf[i++] = '.';
    buf[i++] = '0' + frac;
    buf[i++] = ' ';
    buf[i++] = unit;
    buf[i]   = '\0';
}

// Screen 2: show temperature in Celsius only
static void showTempC(float avgC)
{
    char line[10];
    buildTempStr(avgC, 'C', line);
    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, "Temp",
                                AUTO_STRING_LENGTH, 48, 28, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, line,
                                AUTO_STRING_LENGTH, 48, 48, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}

// Screen 3: show temperature in Fahrenheit only
static void showTempF(float avgC)
{
    char line[10];
    buildTempStr(avgC * 9.0f / 5.0f + 32.0f, 'F', line);
    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, "Temp",
                                AUTO_STRING_LENGTH, 48, 28, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, line,
                                AUTO_STRING_LENGTH, 48, 48, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}


// ---------------------------------------------------------------------------
// Pre-lab combined display functions (date+time on one screen, C+F on one)
// ---------------------------------------------------------------------------

// displayTime — pre-lab function: shows date and time together
void displayTime(long unsigned int inTime)
{
    unsigned char month, day, hour, minute, second;
    char dateLine[8];
    char timeLine[10];
    unsigned char i = 0;

    secondsToFields(inTime, &month, &day, &hour, &minute, &second);

    dateLine[0] = monthNames[month - 1][0];
    dateLine[1] = monthNames[month - 1][1];
    dateLine[2] = monthNames[month - 1][2];
    dateLine[3] = ' ';
    dateLine[4] = '0' + day / 10;
    dateLine[5] = '0' + day % 10;
    dateLine[6] = '\0';

    timeLine[i++] = '0' + hour   / 10;
    timeLine[i++] = '0' + hour   % 10;
    timeLine[i++] = ':';
    timeLine[i++] = '0' + minute / 10;
    timeLine[i++] = '0' + minute % 10;
    timeLine[i++] = ':';
    timeLine[i++] = '0' + second / 10;
    timeLine[i++] = '0' + second % 10;
    timeLine[i]   = '\0';

    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, dateLine,
                                AUTO_STRING_LENGTH, 48, 36, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, timeLine,
                                AUTO_STRING_LENGTH, 48, 52, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}

// displayTemp — pre-lab function: shows Celsius and Fahrenheit together
void displayTemp(float inAvgTempC)
{
    char lineC[10], lineF[10];
    buildTempStr(inAvgTempC, 'C', lineC);
    buildTempStr(inAvgTempC * 9.0f / 5.0f + 32.0f, 'F', lineF);

    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, lineC,
                                AUTO_STRING_LENGTH, 48, 36, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, lineF,
                                AUTO_STRING_LENGTH, 48, 52, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}


// Render the edit-mode screen showing current field values
static void renderEditScreen(unsigned char field, unsigned char month,
                             unsigned char day, unsigned char hour,
                             unsigned char minute, unsigned char second)
{
    char line1[10];        // "MMM DD"
    char line2[10];        // "HH:MM:SS"
    const char *fieldLabel;
    unsigned char i;

    // Date line
    line1[0] = monthNames[month - 1][0];
    line1[1] = monthNames[month - 1][1];
    line1[2] = monthNames[month - 1][2];
    line1[3] = ' ';
    line1[4] = '0' + day / 10;
    line1[5] = '0' + day % 10;
    line1[6] = '\0';

    // Time line
    i = 0;
    line2[i++] = '0' + hour / 10;
    line2[i++] = '0' + hour % 10;
    line2[i++] = ':';
    line2[i++] = '0' + minute / 10;
    line2[i++] = '0' + minute % 10;
    line2[i++] = ':';
    line2[i++] = '0' + second / 10;
    line2[i++] = '0' + second % 10;
    line2[i]   = '\0';

    // Field label for the active field
    switch (field)
    {
        case 0:  fieldLabel = "> Month";  break;
        case 1:  fieldLabel = "> Day";    break;
        case 2:  fieldLabel = "> Hour";   break;
        case 3:  fieldLabel = "> Min";    break;
        default: fieldLabel = "> Sec";    break;
    }

    Graphics_clearDisplay(&g_sContext);
    Graphics_drawStringCentered(&g_sContext, "EDIT MODE",
                                AUTO_STRING_LENGTH, 48,  8, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, line1,
                                AUTO_STRING_LENGTH, 48, 30, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, line2,
                                AUTO_STRING_LENGTH, 48, 46, TRANSPARENT_TEXT);
    Graphics_drawStringCentered(&g_sContext, fieldLabel,
                                AUTO_STRING_LENGTH, 48, 70, TRANSPARENT_TEXT);
    Graphics_flushBuffer(&g_sContext);
}
