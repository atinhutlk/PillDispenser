#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

void eepromInit(void);
bool eepromWrite (uint16_t addr, const void *data, size_t len);
bool eepromRead (uint16_t addr, void *data, size_t len);
