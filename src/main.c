#include <stdbool.h>
#include <stdint.h>
#include "lora.h"
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "config.h"
#include "pins.h"
#include "reset.h"
#include "dispenser.h"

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

int main(void)
{
    configHardware();

    loraInit();
    loraSend("BOOT");

    initReset();

    Dispenser device = {0};
    initDispenser(&device);

    while (true) {
        runDispenser(&device);
        sleep_ms(5);
    }
}
