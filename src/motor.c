#include <stdbool.h>
#include <stdio.h>
#include "config.h"
#include "pins.h"
#include "led.h"
#include "pico/stdlib.h"

// Turn each of the four motor coils on or off.
static void setCoils(bool a, bool b, bool c, bool d)
{
    gpio_put(MOTOR_A, a);
    gpio_put(MOTOR_B, b);
    gpio_put(MOTOR_C, c);
    gpio_put(MOTOR_D, d);
}

static void stepMotor(bool forward)
{
    static const int halfStep[8][4] = {
        {1, 0, 0, 0},
        {1, 1, 0, 0},
        {0, 1, 0, 0},
        {0, 1, 1, 0},
        {0, 0, 1, 0},
        {0, 0, 1, 1},
        {0, 0, 0, 1},
        {1, 0, 0, 1}};
    static int phase = 0;

    phase = forward ? (phase + 1) % 8 : (phase + 7) % 8;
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
        stepMotor(true);

        bool current = gpio_get(OPTO);
        if (previous && !current) {
            if (firstEdge < 0) {
                firstEdge = step;
            } else if (step - firstEdge >= MIN_REV_STEPS) {
                for (int i = 0; i < OFFSET_STEPS; i++) {
                    stepMotor(true);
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
    ledSet(false);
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
    for (int i = 0; i < 512; i++) {
        stepMotor(true);
    }

    setCoils(0, 0, 0, 0);
}

// Turn backwards past the opto notch, then forward to slot 0.
// Returns false if the notch isn't found within maxSteps.
bool homeBackward(int maxSteps)
{
    bool seenNotch = false;
    int step = 0;

    // 1. Back up until we've been in the notch and come out the far side
    for (; step < maxSteps; step++) {
        stepMotor(false);
        if (!gpio_get(OPTO)) {
            seenNotch = true;
        } else if (seenNotch) {
            break;
        }
    }
    if (!seenNotch || step == maxSteps) {
        setCoils(0, 0, 0, 0);
        return false;
    }

    // 2. Creep forward to the falling edge calibration uses
    bool previous = gpio_get(OPTO);
    for (step = 0; step < STEPS_PER_SLOT; step++) {
        stepMotor(true);
        bool current = gpio_get(OPTO);
        if (previous && !current) {
            break;
        }
        previous = current;
    }
    if (step == STEPS_PER_SLOT) {
        setCoils(0, 0, 0, 0);
        return false;
    }

    // 3. Same offset as calibration -> slot 0 lines up with the hole
    for (int i = 0; i < OFFSET_STEPS; i++) {
        stepMotor(true);
    }
    setCoils(0, 0, 0, 0);
    return true;
}

void moveSlots(int count)
{
    for (int i = 0; i < count * STEPS_PER_SLOT; i++) {
        stepMotor(true);
    }
    setCoils(0, 0, 0, 0);
}
