#pragma once
#include "storage.h"

typedef struct {
    Cycle cycle;
    bool storageError;
    uint64_t timerStart;
} Dispenser;

void initDispenser(Dispenser *device);
void runDispenser(Dispenser *device);
