#pragma once

#include <stdbool.h>
#include "config.h"

bool sendCommand(const char *command, const char *prefix, char line[REPLY_SIZE]);
void testLoRa(void);
