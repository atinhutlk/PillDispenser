#include <stdbool.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "pins.h"
#include "config.h"
#include "led.h"
#include "button.h"
#include "piezo.h"
#include "lora.h"
#include "motor.h"
#include <stdio.h>

#include "dispenser.h"

static void storageFault(Dispenser *device)
{
    stopMotor();
    device->storageError = true;
    ledSet(true);
    puts("EEPROM error. Motor stopped. Check storage before restarting.");
}

static bool setPhase(Dispenser *device, Phase phase)
{
    device->cycle.phase = phase;
    if (saveCycle(&device->cycle)) {
        return true;
    }
    storageFault(device);
    return false;
}

static void stopRecovery(Dispenser *device)
{
    stopMotor();
    setPhase(device, RECOVERING);
    puts("Empty wheel, then press SW0 to recalibrate.");
}

void initDispenser(Dispenser *device)
{
    storageInit();
    ReadResult result = loadCycle(&device->cycle);
    if (result == RECORD_ERROR) {
        storageFault(device);
        return;
    }
    ledBlinkStart();
    device->timerStart = time_us_64();
    if (result == RECORD_EMPTY) {
        puts("Press SW0 to calibrate.");
        return;
    }
    if (device->cycle.phase == READY) {
        puts("Ready. Press SW0 to start.");
    } else if (device->cycle.phase == IDLE) {
        puts("Press SW0 to calibrate.");
    } else if (device->cycle.phase == TIMING) {
        printf("Resuming. Slot %u in 30 seconds.\n", device->cycle.slotsUsed + 1u);
    } else if (device->cycle.phase == LEAVE_OPENING || device->cycle.phase == ENTER_OPENING) {
        printf("Resuming alignment to slot %u.\n", (unsigned)device->cycle.slotsUsed);
    }
    ledSet(device->cycle.phase == READY);
    if (device->cycle.phase == MEASURE || device->cycle.phase == RECOVERING) {
        stopRecovery(device);
    }
}

void runDispenser(Dispenser *device)
{
    if (device->storageError) {
        return;
    }
    Phase state = device->cycle.phase;
    int currentSlot = device->cycle.slotsUsed;

    // Blink while waiting for SW0 to start calibration.
    if (state == IDLE || state == RECOVERING) {
        ledBlinkUpdate();
    }

    switch (state) {
        case IDLE:
            if (buttonPressed(SW0)) {
                setPhase(device, MEASURE);
            } else if (buttonPressed(SW1)) {
                puts("Piezo Test Started");
                testPiezo();
            } else if (buttonPressed(SW2)) {
                testLoRa();
            }
            break;

        case MEASURE:
            puts("Calibrating wheel.");
            if (calibrateMotor()) {
                ledSet(true);
                if (setPhase(device, READY)) {
                    puts("Ready. Press SW0 to start.");
                }
            } else {
                ledBlinkStart();
                setPhase(device, IDLE);
            }
            break;

        case READY:
            if (buttonPressed(SW0)) {
                device->cycle.slotsUsed = 0;
                device->cycle.drops = 0;
                if (!setPhase(device, TIMING)) {
                    break;
                }
                device->timerStart = time_us_64();
                ledSet(false);
                puts("Cycle started. Slot 1 in 30 seconds.");
            } else if (buttonPressed(SW1)) {
                testPiezo();
            } else if (buttonPressed(SW2)) {
                testLoRa();
            }
            break;

        case TIMING:
            if (time_us_64() - device->timerStart >= DISPENSE_INTERVAL_US) {
                device->timerStart += DISPENSE_INTERVAL_US;
                ledSet(true);

                if (!setPhase(device, MOVING)) {
                    break;
                }
                startDropCheck();
                moveOneSlot();
                sleep_ms(DROP_WAIT_MS);

                bool dropDetected = wasDropped();
                if (dropDetected) {
                    device->cycle.drops |= 1u << currentSlot;
                }
                currentSlot++;
                device->cycle.slotsUsed = currentSlot;
                if (currentSlot == PILL_COUNT) {
                    setPhase(device, IDLE);
                } else {
                    setPhase(device, TIMING);
                }
                if (device->storageError) {
                    break;
                }

                printf("Slot %d | %s\n", currentSlot, dropDetected ? "DROP" : "NO DROP");
                ledSet(false);

                if (!dropDetected) {
                    ledFlash(NO_DROP_BLINKS);
                }

                if (currentSlot == PILL_COUNT) {
                    puts("Cycle complete. Press SW0 to calibrate.");
                    sleep_ms(1000);
                    ledBlinkStart();
                }
            }
            break;

        // A restart during a turn leaves MOVING in EEPROM.
        case MOVING:
            printf("Slot %d interrupted. Drop outcome unknown.\n", currentSlot + 1);
            printf("Realigning to slot %d.\n", currentSlot);
            if (findOpening(currentSlot)) {
                setPhase(device, LEAVE_OPENING);
            } else {
                stopRecovery(device);
            }
            break;

        case LEAVE_OPENING:
            if (leaveOpening()) {
                setPhase(device, ENTER_OPENING);
            } else {
                stopRecovery(device);
            }
            break;

        case ENTER_OPENING:
            if (!enterOpening()) {
                stopRecovery(device);
                break;
            }
            // If power fails during alignment, start from the opto opening again.
            if (setPhase(device, MOVING)) {
                alignUsedSlot(currentSlot);
                if (setPhase(device, TIMING)) {
                    device->timerStart = time_us_64();
                    printf("Aligned at slot %d. Slot %d will run in 30 seconds.\n",
                           currentSlot, currentSlot + 1);
                }
            }
            break;

        case RECOVERING:
            if (buttonPressed(SW0)) {
                setPhase(device, MEASURE);
            }
            break;
    }
}
