#include <stdbool.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"

#define MOTOR_A 2
#define MOTOR_B 3
#define MOTOR_C 6
#define MOTOR_D 13
#define SW0 9
#define SW1 8
#define SW2 7
#define PIEZO_LED 21
#define LORA_LED 22
#define PIEZO 27
#define LORA_UART uart1
#define LORA_TX 4
#define LORA_RX 5
#define LORA_BAUD 9600
#define REPLY_SIZE 100
#define STATUS_LED 20
#define OPTO 28
#define STEP_DELAY_MS 3
#define OFFSET_STEPS 150 // 150 tested

// The dispenser wheel measured 4096 half-steps per revolution.
#define MIN_REV_STEPS 4000
#define MAX_REV_STEPS 4300

typedef enum {
    IDLE,
    MEASURE,
    READY,
    TIMING
} DispenserState;

static bool buttonPressed(uint pin);
static void configHardware(void);
static bool testMotor(void);
static void testPiezo(void);
static void testLoRa(void);
static bool sendCommand(const char *command, const char *prefix, char line[REPLY_SIZE]);
static void setCoils(bool a, bool b, bool c, bool d);
static int measureRevolution(void);

int main(void)
{
    configHardware();
    DispenserState state = IDLE;
    bool ledOn = false;
    uint64_t lastBlink = time_us_64();
    uint64_t timerStart = 0;

    while (true) {
        switch (state) {
        case IDLE:
            if (time_us_64() - lastBlink >= 250000) {
                ledOn = !ledOn;
                gpio_put(STATUS_LED, ledOn);
                lastBlink = time_us_64();
            }
            if (buttonPressed(SW0)) {
                state = MEASURE;
            } else if (buttonPressed(SW1)) {
                testPiezo();
            } else if (buttonPressed(SW2)) {
                testLoRa();
            }
            break;

        case MEASURE:
            if (testMotor()) {
                gpio_put(STATUS_LED, 1);
                state = READY;
            } else {
                ledOn = false;
                lastBlink = time_us_64();
                state = IDLE;
            }
            break;

        case READY:
            if (buttonPressed(SW0)) {
                timerStart = time_us_64();
                gpio_put(STATUS_LED, 0);
                puts("Timer started");
                state = TIMING;
            } else if (buttonPressed(SW1)) {
                testPiezo();
            } else if (buttonPressed(SW2)) {
                testLoRa();
            }
            break;

        case TIMING:
            if (time_us_64() - timerStart >= 30000000) {
                puts("30 seconds elapsed");
                gpio_put(STATUS_LED, 1);
                state = READY;
            }
            break;
        }
        sleep_ms(5);
    }
}

// Set up the buttons, LEDs, motor, sensors and LoRa UART.
static void configHardware(void)
{
    stdio_init_all();

    // Keep the motor coils off until SW0 starts the wheel.
    gpio_init(MOTOR_A);
    gpio_set_dir(MOTOR_A, GPIO_OUT);
    gpio_put(MOTOR_A, 0);
    gpio_init(MOTOR_B);
    gpio_set_dir(MOTOR_B, GPIO_OUT);
    gpio_put(MOTOR_B, 0);
    gpio_init(MOTOR_C);
    gpio_set_dir(MOTOR_C, GPIO_OUT);
    gpio_put(MOTOR_C, 0);
    gpio_init(MOTOR_D);
    gpio_set_dir(MOTOR_D, GPIO_OUT);
    gpio_put(MOTOR_D, 0);

    // Motor status, piezo test window and LoRa activity LEDs.
    gpio_init(STATUS_LED);
    gpio_set_dir(STATUS_LED, GPIO_OUT);
    gpio_put(STATUS_LED, 0);
    gpio_init(PIEZO_LED);
    gpio_set_dir(PIEZO_LED, GPIO_OUT);
    gpio_put(PIEZO_LED, 0);
    gpio_init(LORA_LED);
    gpio_set_dir(LORA_LED, GPIO_OUT);
    gpio_put(LORA_LED, 0);

    // Pressing a button connects its input to ground.
    gpio_init(SW0);
    gpio_set_dir(SW0, GPIO_IN);
    gpio_pull_up(SW0);
    gpio_init(SW1);
    gpio_set_dir(SW1, GPIO_IN);
    gpio_pull_up(SW1);
    gpio_init(SW2);
    gpio_set_dir(SW2, GPIO_IN);
    gpio_pull_up(SW2);
    gpio_init(OPTO);
    gpio_set_dir(OPTO, GPIO_IN);
    gpio_pull_up(OPTO);
    gpio_init(PIEZO);
    gpio_set_dir(PIEZO, GPIO_IN);
    gpio_pull_up(PIEZO);

    // GP4 sends commands to the module. GP5 receives its replies.
    uart_init(LORA_UART, LORA_BAUD);
    gpio_set_function(LORA_TX, GPIO_FUNC_UART);
    gpio_set_function(LORA_RX, GPIO_FUNC_UART);
}

// Return true once the button has been pressed and released.
static bool buttonPressed(uint pin)
{
    if (gpio_get(pin) == 1) {
        return false;
    }
    sleep_ms(20);
    if (gpio_get(pin) == 1) {
        return false;
    }
    while (true) {
        while (gpio_get(pin) == 0) {
            sleep_ms(5);
        }
        sleep_ms(20);
        if (gpio_get(pin) == 1) {
            return true;
        }
    }
}

// Run the wheel test and print the number of steps per turn.
static bool testMotor(void)
{
    gpio_put(STATUS_LED, 0);
    int steps = measureRevolution();
    setCoils(0, 0, 0, 0);

    if (steps == 0) {
        puts("Opto timeout. Check motor movement and GP28.");
    } else {
        printf("Steps per revolution: %d | Offset : %d\n",
       steps, OFFSET_STEPS);
    }
    return steps > 0;
}

// Count falling edges from the piezo for five seconds.
static void testPiezo(void)
{
    bool previous = gpio_get(PIEZO);
    gpio_put(PIEZO_LED, 1);
    unsigned edges = 0;
    uint64_t start = time_us_64();
    while (time_us_64() - start < 5000000) {
        bool current = gpio_get(PIEZO);
        if (previous && !current) {
            ++edges;
        }
        previous = current;
    }
    gpio_put(PIEZO_LED, 0);
    printf("Piezo falling edges observed: %u\n", edges);
}

// Send an AT command and wait up to 500 ms for the expected reply.
static bool sendCommand(const char *command, const char *prefix, char line[REPLY_SIZE])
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
static void testLoRa(void)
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

// Turn each of the four motor coils on or off.
static void setCoils(bool a, bool b, bool c, bool d)
{
    gpio_put(MOTOR_A, a);
    gpio_put(MOTOR_B, b);
    gpio_put(MOTOR_C, c);
    gpio_put(MOTOR_D, d);
}

// Count half-steps between two passes of the wheel slot. Return zero on timeout.
static int measureRevolution(void)
{
    const int halfStep[8][4] = {
        {1, 0, 0, 0},
        {1, 1, 0, 0},
        {0, 1, 0, 0},
        {0, 1, 1, 0},
        {0, 0, 1, 0},
        {0, 0, 1, 1},
        {0, 0, 0, 1},
        {1, 0, 0, 1}
    };
    int phase = 0;
    int firstEdge = -1;
    bool previous = gpio_get(OPTO);

    // Measure one turn between two falling edges at the same wheel slot.
    for (int step = 1; step <= 2 * MAX_REV_STEPS; ++step) {
        setCoils(halfStep[phase][0], halfStep[phase][1],
                 halfStep[phase][2], halfStep[phase][3]);
        sleep_ms(STEP_DELAY_MS);
        phase++;
        if (phase == 8) {
            phase = 0;
        }

        bool current = gpio_get(OPTO);
        if (previous && !current) {
            if (firstEdge < 0) {
                firstEdge = step;
            }
            else if (step - firstEdge >= MIN_REV_STEPS) {
                for (int i = 0; i < OFFSET_STEPS; i++) {
                    setCoils(halfStep[phase][0], halfStep[phase][1],
                             halfStep[phase][2], halfStep[phase][3]);
                    sleep_ms(STEP_DELAY_MS);
                    phase = (phase + 1) % 8;
                }

                return step - firstEdge;
            }
        }
        if ((firstEdge < 0 && step >= MAX_REV_STEPS) ||
            (firstEdge >= 0 && step - firstEdge >= MAX_REV_STEPS)) {
            break;
        }
        previous = current;
    }
    return 0;
}
