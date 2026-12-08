#include <stdbool.h>
#include <stdio.h>
#include "config.h"
#include "motor.h"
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

static void stepMotor(int direction) {
    static const int halfStep[8][4] = {
        {1, 0, 0, 0},
        {1, 1, 0, 0},
        {0, 1, 0, 0},
        {0, 1, 1, 0},
        {0, 0, 1, 0},
        {0, 0, 1, 1},
        {0, 0, 0, 1},
        {1, 0, 0, 1}
    };
    static int phase = -1;
    if (phase < 0) {
        phase = 0;
    } else {
        phase = (phase + direction + 8) % 8;
    }

    setCoils(halfStep[phase][0], halfStep[phase][1],
             halfStep[phase][2], halfStep[phase][3]);
    sleep_ms(STEP_DELAY_MS);
}

// Count half-steps between two passes of the wheel slot. Return zero on timeout.
static int measureRevolution(void)
{

    int firstEdge = -1;
    bool previous = gpio_get(OPTO);

    // Measure one turn between two falling edges at the same wheel slot.
    for (int step = 1; step <= 2 * MAX_REV_STEPS; ++step) {
        stepMotor(1);

        bool current = gpio_get(OPTO);
        if (previous && !current) {
            if (firstEdge < 0) {
                firstEdge = step;
            } else if (step - firstEdge >= MIN_REV_STEPS) {
                for (int i = 0; i < OFFSET_STEPS; i++) {
                    stepMotor(1);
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
bool calibrateMotor(void)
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

void moveOneSlot(void)
{
    // 4096 half-steps per revolution, 8 slots
    for (int i = 0; i < STEPS_PER_SLOT; i++) {
        stepMotor(1);
    }

    setCoils(0, 0, 0, 0);
}
// Move only as far as the expected opto edge. Stop on a missing edge.
static bool seekOpto(bool level, int direction, int limit)
{
    int steps = 0;
    while (gpio_get(OPTO) != level) {
        if (steps == limit) {
            stopMotor();
            printf("Opto timeout: expected GP28=%d after %d steps (dir %d)\n",
                   level, steps, direction);
            return false;
        }
        stepMotor(direction);
        steps++;
    }
    return true;
}

bool findOpening(unsigned completedSlots)
{
    int limit = (completedSlots + 1) * STEPS_PER_SLOT + OFFSET_STEPS + 32;
    return seekOpto(false, -1, limit);
}

bool leaveOpening(void)
{
    return seekOpto(true, -1, STEPS_PER_SLOT);
}

bool enterOpening(void)
{
    // Allow for gear play after changing direction. Keep the search shorter than one slot.
    return seekOpto(false, 1, 128);
}

void alignUsedSlot(unsigned completedSlots)
{
    int steps = OFFSET_STEPS + completedSlots * STEPS_PER_SLOT;
    for (int i = 0; i < steps; i++) {
        stepMotor(1);
    }
    stopMotor();
}

void stopMotor(void)
{
    setCoils(0, 0, 0, 0);
}
