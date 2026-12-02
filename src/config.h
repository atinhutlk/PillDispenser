#pragma once

#define LORA_UART uart1
#define LORA_BAUD 9600
#define REPLY_SIZE 100
#define STEP_DELAY_MS 3
#define OFFSET_STEPS 150 // 150 tested

// The dispenser wheel measured 4096 half-steps per revolution.
#define MIN_REV_STEPS 4000
#define MAX_REV_STEPS 4300
