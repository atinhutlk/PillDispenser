#include "storage.h"
#include "config.h"
#include "eeprom.h"
#include "crc.h"
#include <stdio.h>
#include <string.h>

// The sequence wraps at 256. At most eight consecutive saves are retained.
#define CYCLE_TAG 0xD2
#define OLD_CYCLE_ADDR 0x7F00
#define OLD_CYCLE_TAG 0xD1
#define RECORD_BYTES 7

static uint16_t slotAddress(unsigned slot)
{
    return STATE_BASE_ADDR + slot * EEPROM_PAGE_SIZE;
}

static bool validCycle(const Cycle *cycle)
{
    return cycle->phase <= ENTER_OPENING && cycle->slotsUsed <= PILL_COUNT &&
           (cycle->drops >> cycle->slotsUsed) == 0 &&
           (cycle->slotsUsed < PILL_COUNT || cycle->phase < TIMING);
}

void storageInit(void)
{
    eepromInit();
}

// Layout: tag, sequence, phase, completed slots, drop bits, CRC high and low.
static ReadResult newest(Cycle *cycle, uint8_t *sequence)
{
    bool found = false;
    bool unknownData = false;
    bool mainRecord = false;
    for (unsigned i = 0; i < STATE_SLOTS; i++) {
        uint8_t data[RECORD_BYTES];
        if (!eepromRead(slotAddress(i), data, sizeof(data))) return RECORD_ERROR;
        if (data[0] == STATE_MAGIC) mainRecord = true;
        if (data[0] == 0xFF) continue;
        unknownData = true;
        uint16_t crc = crc16(data, 5);
        if (data[0] != CYCLE_TAG || data[1] % STATE_SLOTS != i ||
            data[5] != (uint8_t)(crc >> 8) || data[6] != (uint8_t)crc) continue;
        Cycle candidate = {(Phase)data[2], data[3], data[4]};
        if (!validCycle(&candidate)) continue;
        if (!found || (uint8_t)(data[1] - *sequence) < 128) {
            found = true;
            *sequence = data[1];
            *cycle = candidate;
        }
    }
    if (found) return RECORD_OK;
    if (mainRecord) {
        puts("Different EEPROM format. Empty wheel and press encoder to start a new cycle.");
        return RECORD_ERROR;
    }
    if (!unknownData) return RECORD_EMPTY;

    // Import Nhut's earlier eight-byte record on the first boot after updating.
    uint8_t old[8];
    if (!eepromRead(OLD_CYCLE_ADDR, old, sizeof(old)) || old[0] != OLD_CYCLE_TAG)
        return RECORD_ERROR;
    for (unsigned i = 0; i < 4; i++) {
        if ((old[i] ^ old[i + 4]) != 0xFF) return RECORD_ERROR;
    }
    *cycle = (Cycle){(Phase)old[1], old[2], old[3]};
    return validCycle(cycle) ? RECORD_OK : RECORD_ERROR;
}

ReadResult loadCycle(Cycle *cycle)
{
    uint8_t sequence = 0;
    return newest(cycle, &sequence);
}

bool saveCycle(const Cycle *cycle)
{
    Cycle previous;
    uint8_t sequence = 0;
    if (newest(&previous, &sequence) == RECORD_ERROR) return false;
    sequence++;
    uint8_t data[RECORD_BYTES] = {CYCLE_TAG, sequence, cycle->phase, cycle->slotsUsed, cycle->drops};
    uint16_t crc = crc16(data, 5);
    data[5] = (uint8_t)(crc >> 8);
    data[6] = (uint8_t)crc;
    uint8_t check[RECORD_BYTES];
    uint16_t address = slotAddress(sequence % STATE_SLOTS);
    return eepromWrite(address, data, sizeof(data)) &&
           eepromRead(address, check, sizeof(check)) && memcmp(data, check, sizeof(data)) == 0;
}

bool clearCycle(void)
{
    uint8_t empty[8];
    memset(empty, 0xFF, sizeof(empty));
    for (unsigned i = 0; i < STATE_SLOTS; i++) {
        // Only erase the dispenser header at the start of each page.
        if (!eepromWrite(slotAddress(i), empty, sizeof(empty))) return false;
    }
    Cycle cycle;
    return loadCycle(&cycle) == RECORD_EMPTY;
}
