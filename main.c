

#include <stdint.h>
#include <stdbool.h>

#include "inc/hw_memmap.h"
#include "driverlib/gpio.h"
#include "driverlib/sysctl.h"

#include "launchpad.h"
#include "seg7.h"
#include "buzzer.h"


Seg7Display clock_display;

/* ---------- Alarm time digits ---------- */
static int  alarm_digit[4];
static bool alarm_enabled   = false;
static bool alarm_triggered = false;

/* ---------- Event for 1-minute tick ---------- */
static Event minute_event;

/* ---------- SW2 state for edge detection ---------- */
static bool sw2_was_pressed = false;


/* ---------- Helper: set current clock time (HH:MM) ---------- */
static void ClockSet(int hour, int minute)
{
    clock_display.digit[0] = hour / 10;
    clock_display.digit[1] = hour % 10;
    clock_display.digit[2] = minute / 10;
    clock_display.digit[3] = minute % 10;

    clock_display.colon_on = true;    // keep colon on
}

/* ---------- Helper: increment time by 1 minute ---------- */
static void ClockIncrement(void)
{
    int *d = clock_display.digit;


    d[3]++;
    if (d[3] >= 10) {
        d[3] = 0;
        d[2]++;
    }


    if (d[2] >= 6) {
        d[2] = 0;
        d[1]++;
    }


    if (d[1] >= 10) {
        d[1] = 0;
        d[0]++;
    }


    if (d[0] == 2 && d[1] >= 4) {
        d[0] = 0;
        d[1] = 0;
    }
}

/* ---------- Display current time on seg7 ---------- */
static void DisplayTime(void)
{
    Seg7Update(&clock_display);
}

/* ---------- Alarm: set target time (HH:MM) ---------- */
static void AlarmSet(int hour, int minute)
{
    alarm_digit[0] = hour / 10;
    alarm_digit[1] = hour % 10;
    alarm_digit[2] = minute / 10;
    alarm_digit[3] = minute % 10;

    alarm_enabled   = true;
    alarm_triggered = false;
}

/* ---------- Alarm: start/stop buzzer ---------- */
static void AlarmStartBuzzer(void)
{
    BuzzerOn();
    alarm_triggered = true;
}

static void AlarmStopBuzzer(void)
{
    BuzzerOff();
    alarm_triggered = false;
}

/* ---------- Alarm: check if current time == alarm time ---------- */
static void AlarmCheck(void)
{
    if (!alarm_enabled || alarm_triggered) {
        return;
    }

    int *d = clock_display.digit;

    if (d[0] == alarm_digit[0] &&
        d[1] == alarm_digit[1] &&
        d[2] == alarm_digit[2] &&
        d[3] == alarm_digit[3]) {

        AlarmStartBuzzer();
    }
}

/* ---------- Event handler: runs once per minute ---------- */
static void ClockEvent(Event *e)
{
    ClockIncrement();
    AlarmCheck();


    EventSchedule(&minute_event, e->time + 60000);
}

/* ---------- main ---------- */
void main(void)
{
    LaunchPadInit();
    Seg7Init();
    BuzzerInit();

    // Set initial time
    ClockSet(19, 51);

    // Set alarm time
    AlarmSet(19, 52);


    EventInit(&minute_event, ClockEvent);
    EventSchedule(&minute_event, 60000);

    while (true)
    {
        asm("   wfi");      // wait for interrupt
        EventExecute();     // run any due events
        DisplayTime();      // refresh the 7-segment display

        // ---------- SW1 ----------
        if (alarm_triggered &&
            (GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_4) & GPIO_PIN_4) == 0)
        {
            AlarmStopBuzzer();
        }

        // ---------- SW2 increment time by 1 minute per click ----------
        uint32_t sw2_raw = GPIOPinRead(GPIO_PORTF_BASE, GPIO_PIN_0);
        bool sw2_pressed = ((sw2_raw & GPIO_PIN_0) == 0);   // active-low

        // detect new press (edge)
        if (sw2_pressed && !sw2_was_pressed) {
            ClockIncrement();   // +1 minute
            AlarmCheck();       // see if we just hit alarm time
        }

        sw2_was_pressed = sw2_pressed;
    }
}
