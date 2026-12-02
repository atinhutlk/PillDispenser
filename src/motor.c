#include <stdbool.h>
#include <stdio.h>
#include "config.h"
#include "pins.h"
#include "pico/stdlib.h"

// Turn each of the four motor coils on or off.
static void setCoils(bool a, bool b, bool c, bool d)
{
    gpio_put(MOTOR_A, a);
    gpio_put(MOTOR_B, b);
    gpio_put(MOTOR_C, c);
    gpio_put(MOTOR_D, d);
}

// Count half-steps between two passes of the wheel slot. Return zero on timeout.
static int measureRevolution(void)
{
    const int halfStep[8][4] = {
        {1, 0, 0, 0},
        {1, 1, 0, 0},
        {0, 1, 0, 0},
        {0, 1, 1, 0},
        {0, 0, 1, 0},
        {0, 0, 1, 1},
        {0, 0, 0, 1},
        {1, 0, 0, 1}};
    int phase = 0;
    int firstEdge = -1;
    bool previous = gpio_get(OPTO);

    // Measure one turn between two falling edges at the same wheel slot.
    for (int step = 1; step <= 2 * MAX_REV_STEPS; ++step) {
        setCoils(halfStep[phase][0], halfStep[phase][1],
                 halfStep[phase][2], halfStep[phase][3]);
        sleep_ms(STEP_DELAY_MS);
        phase++;
        if (phase == 8) {
            phase = 0;
        }

        bool current = gpio_get(OPTO);
        if (previous && !current) {
            if (firstEdge < 0) {
                firstEdge = step;
            } else if (step - firstEdge >= MIN_REV_STEPS) {
                for (int i = 0; i < OFFSET_STEPS; i++) {
                    setCoils(halfStep[phase][0], halfStep[phase][1],
                             halfStep[phase][2], halfStep[phase][3]);
                    sleep_ms(STEP_DELAY_MS);
                    phase = (phase + 1) % 8;
                }

                return step - firstEdge;
            }
        }
        if ((firstEdge < 0 && step >= MAX_REV_STEPS) ||
            (firstEdge >= 0 && step - firstEdge >= MAX_REV_STEPS)) {
            break;
        }
        previous = current;
    }
    return 0;
}

// Run the wheel test and print the number of steps per turn.
bool testMotor(void)
{
    gpio_put(STATUS_LED, 0);
    int steps = measureRevolution();
    setCoils(0, 0, 0, 0);

    if (steps == 0) {
        puts("Opto timeout. Check motor movement and GP28.");
    } else {
        printf("Steps per revolution: %d | Offset : %d\n",
               steps, OFFSET_STEPS);
    }
    return steps > 0;
}
