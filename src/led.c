#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "config.h"
#include "pins.h"
#include "led.h"

static bool ledOn;
static uint64_t lastBlink;

void ledSet(bool on)
{
    ledOn = on;
    gpio_put(STATUS_LED, on);
}

void ledBlinkStart(void)
{
    ledSet(false);
    lastBlink = time_us_64();
}

void ledBlinkUpdate(void)
{
    if (time_us_64() - lastBlink >= BLINK_INTERVAL_US) {
        ledSet(!ledOn);
        lastBlink += BLINK_INTERVAL_US;
    }
}

void ledFlash(int count)
{
    for (int i = 0; i < count; i++) {
        sleep_ms(200);
        ledSet(true);
        sleep_ms(200);
        ledSet(false);
    }
}
