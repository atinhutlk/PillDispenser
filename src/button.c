#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "button.h"

// Return true once the button has been pressed and released.
bool buttonPressed(uint pin)
{
    if (gpio_get(pin) == 1) {
        return false;
    }
    sleep_ms(20);
    if (gpio_get(pin) == 1) {
        return false;
    }
    while (true) {
        while (gpio_get(pin) == 0) {
            sleep_ms(5);
        }
        sleep_ms(20);
        if (gpio_get(pin) == 1) {
            return true;
        }
    }
}
