#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pins.h"
#include "button.h"
#include "piezo.h"
#include "lora.h"
#include "motor.h"
#include <stdio.h>

typedef enum {
    UNCALIBRATED,
    WORKING
} DispenserState;

static DispenserState state;
static bool ledOn;
static uint64_t lastBlink;
static uint64_t timerStart;

void initDispenser(void)
{
    // TODO: Read the state from EEPROM
    state = UNCALIBRATED;
    ledOn = false;
    lastBlink = time_us_64();
}

void runDispenser()
{
    switch (state) {
    case UNCALIBRATED:
        if (time_us_64() - lastBlink >= 250000) {
            ledOn = !ledOn;
            gpio_put(STATUS_LED, ledOn);
            lastBlink = time_us_64();
        }
        if (buttonPressed(SW0)) {
            // Calibrate the motor
            if (testMotor()) {
                gpio_put(STATUS_LED, 1);
                state = READY;
            } else {
                ledOn = false;
                lastBlink = time_us_64();
                state = UNCALIBRATED;
            }
        } else if (buttonPressed(SW1)) {
            testPiezo();
        } else if (buttonPressed(SW2)) {
            testLoRa();
        }
        break;

    case WORKING:
        timerStart = time_us_64();
        gpio_put(STATUS_LED, 0);
        puts("Timer started");
        if (time_us_64() - timerStart >= 30000000) {
            puts("30 seconds elapsed");
            gpio_put(STATUS_LED, 1);
        }
        break;
    }
}
