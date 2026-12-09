#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "config.h"

// Send an AT command and wait up to timeoutMs for a reply starting with prefix.
bool sendCommand(const char *command, const char *prefix, char line[REPLY_SIZE], uint32_t timeoutMs);

// Check the module, set up OTAA and join the network. Call once at boot.
bool loraInit(void);

// Send a short text message. Returns false if not joined or the send fails.
bool loraSend(const char *text);

// SW2 test: check the module and print its version and DevEUI.
void testLoRa(void);
