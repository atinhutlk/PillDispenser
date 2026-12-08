#include "reset.h"
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "hardware/structs/watchdog.h"
#include "pins.h"
#include "motor.h"
#include "storage.h"
#include <stdio.h>

// Keep the encoder request across a watchdog reboot.
#define RESET_CYCLE_REQUEST 0x4359434Cu

static void encoderPressed(uint gpio, uint32_t events)
{
    if (gpio == ENCODER_SW && (events & GPIO_IRQ_EDGE_FALL)) {
        stopMotor();
        watchdog_hw->scratch[0] = RESET_CYCLE_REQUEST;
        watchdog_reboot(0, 0, 0);
        while (true) {
            tight_loop_contents();
        }
    }
}

void initReset(void)
{
    gpio_init(ENCODER_SW);
    gpio_set_dir(ENCODER_SW, GPIO_IN);
    gpio_pull_up(ENCODER_SW);

    // Wait for release so a held switch triggers just one reset.
    do {
        while (!gpio_get(ENCODER_SW)) {
            sleep_ms(5);
        }
        sleep_ms(30);
    } while (!gpio_get(ENCODER_SW));
    gpio_set_irq_enabled_with_callback(ENCODER_SW, GPIO_IRQ_EDGE_FALL, true, encoderPressed);

    if (watchdog_hw->scratch[0] == RESET_CYCLE_REQUEST) {
        storageInit();
        if (!clearCycle()) {
            puts("EEPROM reset failed. Check EEPROM, then press encoder to retry.");
            while (true) {
                sleep_ms(100);
            }
        }
        watchdog_hw->scratch[0] = 0;
        puts("Reset complete. Saved cycle cleared.");
        puts("Take the leftover medicines out before continue!!!!!!");
    }
}
