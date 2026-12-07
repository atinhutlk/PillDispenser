#include "pico/stdlib.h"
#include "pins.h"
#include <stdio.h>
#include "piezo.h"
#include "hardware/structs/io_bank0.h"

// Check pulse from the piezo for five seconds.
void testPiezo(void)
{
    gpio_put(PIEZO_LED, 1);
    startDropCheck();
    sleep_ms(5000);
    bool detected = wasDropped();
    gpio_put(PIEZO_LED, 0);

    puts(detected ? "Piezo detected" : "No pulse detected");
}

void startDropCheck(void)
{
    gpio_acknowledge_irq(PIEZO, GPIO_IRQ_EDGE_FALL);
}

bool wasDropped(void)
{
    return (io_bank0_hw->intr[3] & IO_BANK0_INTR3_GPIO27_EDGE_LOW_BITS) != 0;
}