#include <stdbool.h>
#include "config.h"
#include "pins.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include <string.h>
#include "lora.h"
#include <stdio.h>
#include <ctype.h>

// Send an AT command and wait up to 500 ms for the expected reply.
bool sendCommand(const char *command, const char *prefix, char line[REPLY_SIZE])
{
    uart_puts(LORA_UART, command);
    uart_puts(LORA_UART, "\r\n");
    size_t used = 0;
    bool overflow = false;
    uint64_t start = time_us_64();
    while (time_us_64() - start < 500000) {
        if (!uart_is_readable(LORA_UART)) {
            continue;
        }
        char ch = uart_getc(LORA_UART);
        if (ch == '\r' || ch == '\n') {
            line[used] = '\0';
            if (!overflow && strncmp(line, prefix, strlen(prefix)) == 0) {

                return true;
            }
            used = 0;
            overflow = false;
        } else if (used < REPLY_SIZE - 1) {
            line[used] = ch;
            used++;
        } else {
            overflow = true;
        }
    }
    return false;
}

// Check the eight hex pairs and print the ID
static bool printDevEui(const char *value)
{
    char id[17];
    int count = 0;
    while (*value == ' ') {
        value++;
    }
    for (int pair = 0; pair < 8; pair++) {
        for (int digit = 0; digit < 2; digit++) {
            unsigned char ch = (unsigned char)*value;
            if (!isxdigit(ch)) {
                return false;
            }
            id[count++] = (char)tolower(ch);
            value++;
        }
        if (pair < 7) {
            if (*value != ':') {
                return false;
            }
            value++;
        }
    }
    if (*value != '\0') {
        return false;
    }
    id[count] = '\0';
    puts(id);
    return true;
}

// Check the LoRa connection, then read the version and device ID.
void testLoRa(void)
{
    char reply[REPLY_SIZE];
    const char *idPrefix = "+ID: DevEui,";
    gpio_put(LORA_LED, 1);
    bool connected = false;
    for (int attempt = 0; attempt < 5; attempt++) {
        if (sendCommand("AT", "+AT: OK", reply) && strcmp(reply, "+AT: OK") == 0) {
            connected = true;
            break;
        }
    }
    if (!connected) {
        puts("module not responding");
    } else {
        puts("Connected to LoRa module");
        if (!sendCommand("AT+VER", "+VER:", reply)) {
            puts("Module stopped responding");
        } else {
            puts(reply);
            if (!sendCommand("AT+ID=DevEui", idPrefix, reply)) {
                puts("Module stopped responding");
            } else if (!printDevEui(reply + strlen(idPrefix))) {
                puts("Invalid DevEUI");
            }
        }
    }
    gpio_put(LORA_LED, 0);
}
