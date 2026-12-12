#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "pins.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include <string.h>
#include "lora.h"
#include <stdio.h>
#include <ctype.h>
#include "lora_key.h"

static bool joined = false;

// Read one non-empty line, or give up at the deadline.
static bool readLine(char line[REPLY_SIZE], uint64_t deadline)
{
    size_t used = 0;
    while (time_us_64() < deadline) {
        if (!uart_is_readable(LORA_UART))
            continue;
        char ch = uart_getc(LORA_UART);
        if (ch == '\r' || ch == '\n') {
            if (used == 0)
                continue;
            line[used] = '\0';
            return true;
        }
        if (used < REPLY_SIZE - 1)
            line[used++] = ch;
    }
    return false;
}

bool sendCommand(const char *command, const char *prefix, char line[REPLY_SIZE], uint32_t timeoutMs)
{
    while (uart_is_readable(LORA_UART))
        uart_getc(LORA_UART); // drop stale replies
    uart_puts(LORA_UART, command);
    uart_puts(LORA_UART, "\r\n");
    uint64_t deadline = time_us_64() + timeoutMs * 1000ull;
    while (readLine(line, deadline)) {
        if (strncmp(line, prefix, strlen(prefix)) == 0)
            return true;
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
        if (sendCommand("AT", "+AT: OK", reply, 1000) && strcmp(reply, "+AT: OK") == 0) {
            connected = true;
            break;
        }
    }
    if (!connected) {
        puts("module not responding");
    } else {
        puts("Connected to LoRa module");
        if (!sendCommand("AT+VER", "+VER:", reply, 1000)) {
            puts("Module stopped responding");
        } else {
            puts(reply);
            if (!sendCommand("AT+ID=DevEui", idPrefix, reply, 1000)) {
                puts("Module stopped responding");
            } else if (!printDevEui(reply + strlen(idPrefix))) {
                puts("Invalid DevEUI");
            }
        }
    }
    gpio_put(LORA_LED, 0);
}

static bool joinOnce(void)
{
    char line[REPLY_SIZE];
    bool ok = false;
    if (!sendCommand("AT+JOIN", "+JOIN:", line, 1000))
        return false;
    uint64_t deadline = time_us_64() + 20000000ull;
    do {
        puts(line);
        if (strstr(line, "Network joined") || strstr(line, "Joined already"))
            ok = true; // "Network joined" / "Joined already"
        if (strstr(line, "Done") || strstr(line, "already"))
            return ok;
    } while (readLine(line, deadline));
    return false;
}

bool loraInit(void)
{
    char r[REPLY_SIZE];
    bool alive = false;
    for (int i = 0; i < 5 && !alive; i++)
        alive = sendCommand("AT", "+AT: OK", r, 500);
    if (!alive) {
        puts("LoRa module not responding");
        return false;
    }

    if (!sendCommand("AT+MODE=LWOTAA", "+MODE: LWOTAA", r, 1000) ||
        !sendCommand("AT+KEY=APPKEY,\"" LORA_APPKEY "\"", "+KEY: APPKEY", r, 1000) ||
        !sendCommand("AT+CLASS=A", "+CLASS: A", r, 1000) ||
        !sendCommand("AT+PORT=8", "+PORT: 8", r, 1000)) {
        puts("LoRa setup failed");
        return false;
    }
    for (int i = 0; i < LORA_JOIN_TRIES && !joined; i++)
        joined = joinOnce();
    puts(joined ? "LoRa joined" : "LoRa join failed");
    return joined;
}

bool loraSend(const char *text)
{
    if (!joined)
        return false;
    char cmd[REPLY_SIZE], line[REPLY_SIZE];
    snprintf(cmd, sizeof cmd, "AT+MSG=\"%s\"", text);
    if (!sendCommand(cmd, "+MSG: Start", line, 1000))
        return false;
    uint64_t deadline = time_us_64() + 15000000ull;
    while (readLine(line, deadline)) {
        if (strcmp(line, "+MSG: Done") == 0)
            return true;
    }
    return false;
}
