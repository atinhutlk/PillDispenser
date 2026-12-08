#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    IDLE,
    MEASURE,
    READY,
    TIMING,
    MOVING,
    RECOVERING,
    LEAVE_OPENING,
    ENTER_OPENING
} Phase;

typedef struct {
    Phase phase;
    uint8_t slotsUsed;
    uint8_t drops;  // Bit 0 is slot 1. Only completed slots have a result.
} Cycle;

typedef enum {
    RECORD_OK,
    RECORD_EMPTY,
    RECORD_ERROR
} ReadResult;

void storageInit(void);
ReadResult loadCycle(Cycle *cycle);
bool saveCycle(const Cycle *cycle);
bool clearCycle(void);
