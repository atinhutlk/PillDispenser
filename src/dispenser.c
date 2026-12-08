#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pins.h"
#include "button.h"
#include "piezo.h"
#include "lora.h"
#include "led.h"
#include "motor.h"
#include "eeprom.h"
#include "crc.h"
#include <stdio.h>

typedef enum {
    UNCALIBRATED,
    DISPENSING
} DispenserState;

typedef struct {
    uint8_t magic;
    DispenserState state;
    bool turning;
    bool dropped;
    uint8_t currentSlot;
    uint32_t seq;
    uint16_t crc;
} SavedState;

static DispenserState state;
static int currentSlot;
static bool turning;
static uint32_t seq; // save counter, highest is the newest save
static uint64_t timerStart;

static uint16_t slotAddr(uint32_t n)
{
    return STATE_BASE_ADDR + (n % STATE_SLOTS) * 64;
}

static bool isValid(const SavedState *s)
{
    return s->magic == STATE_MAGIC &&
           s->crc == crc16((const uint8_t *)s, offsetof(SavedState, crc));
}

static void saveState(void)
{
    SavedState s;
    memset(&s, 0, sizeof s);
    seq++;
    s.magic = STATE_MAGIC;
    s.state = state;
    s.currentSlot = currentSlot;
    s.turning = turning;
    s.seq = seq;
    s.crc = crc16((const uint8_t *)&s, offsetof(SavedState, crc));
    if (!eepromWrite(slotAddr(seq), &s, sizeof s)) {
        puts("EEPROM write failed");
    }
}

static bool loadState(void)
{
    SavedState s, best;
    bool found = false;
    for (int i = 0; i < STATE_SLOTS; i++) {
        if (eepromRead(slotAddr(i), &s, sizeof s) && isValid(&s) &&
            (!found || s.seq > best.seq)) {
            best = s;
            found = true;
        }
    }
    if (!found) {
        return false;
    }
    state = best.state;
    currentSlot = best.currentSlot;
    turning = best.turning;
    seq = best.seq;
    return true;
}

// Power died while moving from currentSlot to currentSlot + 1.
static void recoverMidTurn(void)
{
    puts("Power lost mid-turn, recovering");

    // Wheel is at most (currentSlot + 1) slots past slot 0; allow a bit extra for the notch
    int maxSteps = (currentSlot + 1) * STEPS_PER_SLOT + STEPS_PER_SLOT / 2;

    // Turn backwards until it finds the opto notch
    if (!homeBackward(maxSteps)) {
        puts("Recovery failed: opto not found");
        state = UNCALIBRATED;
        currentSlot = 0;
        turning = false;
        saveState();
        return;
    }

    // back over the already-empty compartments
    moveSlots(currentSlot);
    startDropCheck();
    moveSlots(1); // finish the interrupted dispense
    sleep_ms(DROP_WAIT_MS);
    bool dropped = wasDropped();

    currentSlot++;
    turning = false;
    saveState();
    printf("Recovered | Slot %d | %s\n", currentSlot, dropped ? "DROP" : "NO DROP");

    if (currentSlot == PILL_COUNT) {
        puts("Cycle complete");
        state = UNCALIBRATED;
        currentSlot = 0;
        saveState();
    }
}

void initDispenser(void)
{
    eepromInit();
    if (!loadState() || state != DISPENSING) {
        state = UNCALIBRATED;
        currentSlot = 0;
        turning = false;
    } else if (turning) {
        puts("Power lost mid-turn");
        recoverMidTurn();
    } else {
        printf("Resuming at slot %d\n", currentSlot);
    }
    ledBlinkStart();
    timerStart = time_us_64();
}

void runDispenser(void)
{
    switch (state) {
    case UNCALIBRATED:
        ledBlinkUpdate();
        if (buttonPressed(SW0)) {
            if (calibrateMotor()) {
                currentSlot = 0;
                turning = false;
                state = DISPENSING;
                saveState(); // SAVE: calibrated, slot 0
                timerStart = time_us_64();
                gpio_put(STATUS_LED, 0);
                puts("Timer started");
            } else {
                // Restart blinking
                ledBlinkStart();
            }
        } else if (buttonPressed(SW1)) {
            puts("Piezo Test Started");
            testPiezo();
        } else if (buttonPressed(SW2)) {
            testLoRa();
        }
        break;

    case DISPENSING:
        if (time_us_64() - timerStart >= 30000000ULL) {
            timerStart += 30000000ULL;
            puts("30 seconds elapsed");
            gpio_put(STATUS_LED, 1);

            turning = true;
            saveState(); // SAVE: about to move

            startDropCheck();
            moveOneSlot();
            currentSlot++;
            turning = false;
            saveState(); // SAVE: move finished

            sleep_ms(200);
            bool dropDetected = wasDropped();
            printf("Slot %d | %s\n", currentSlot,
                   dropDetected ? "DROP" : "NO DROP");
            gpio_put(STATUS_LED, 0);

            if (!dropDetected) {
                for (int i = 0; i < 5; i++) {
                    sleep_ms(200);
                    gpio_put(STATUS_LED, 1);
                    sleep_ms(200);
                    gpio_put(STATUS_LED, 0);
                }
            }

            if (currentSlot == 7) {
                puts("Cycle complete");
                state = UNCALIBRATED;
                currentSlot = 0;
                saveState(); // SAVE: back to uncalibrated
                puts("Return to UNCALIBRATED State");
                ledBlinkStart();
            }
        }
        break;
    }
}
