#include "pico/stdlib.h"
#include "pins.h"
#include <stdio.h>

// Count falling edges from the piezo for five seconds.
void testPiezo(void)
{
    bool previous = gpio_get(PIEZO);
    gpio_put(PIEZO_LED, 1);
    unsigned edges = 0;
    uint64_t start = time_us_64();
    while (time_us_64() - start < 5000000) {
        bool current = gpio_get(PIEZO);
        if (previous && !current) {
            ++edges;
        }
        previous = current;
    }
    gpio_put(PIEZO_LED, 0);
    printf("Piezo falling edges observed: %u\n", edges);
}
