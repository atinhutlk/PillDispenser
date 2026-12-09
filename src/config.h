#pragma once

// Dispenser behavior
#define SLOT_COUNT 8 // compartments on the wheel
#define PILL_COUNT (SLOT_COUNT - 1) // slot 0 is the calibration slot
#define DISPENSE_INTERVAL_US 30000000ULL // 30 s between pills
#define DROP_WAIT_MS 200 // let the pill fall before checking
#define NO_DROP_BLINKS 5
#define BLINK_INTERVAL_US 250000ULL // UNCALIBRATED blink rate

// Stepper motor
#define STEP_DELAY_MS 3
#define STEPS_PER_REV 4096 // measured half-steps per revolution
#define STEPS_PER_SLOT (STEPS_PER_REV / SLOT_COUNT)
#define MIN_REV_STEPS 4000 // calibration accepts 4000–4300
#define MAX_REV_STEPS 4300
#define OFFSET_STEPS 150 // opto edge → slot 0, tested

// LoRa
#define LORA_UART uart1
#define LORA_BAUD 9600
#define REPLY_SIZE 100

// EEPROM (24C256, 32 KB)
#define EEPROM_I2C i2c0
#define EEPROM_BAUD 100000
#define EEPROM_ADDR 0x50
#define EEPROM_SIZE 32768 // 0x0000–0x7FFF
#define EEPROM_PAGE_SIZE 64
#define EEPROM_WRITE_MS 10

// Saved state (ring of slots at the end of the EEPROM)
#define STATE_MAGIC 0xA5
#define STATE_SLOTS 8
#define STATE_BASE_ADDR (EEPROM_SIZE - STATE_SLOTS * EEPROM_PAGE_SIZE) // 0x7E00

// LoRa
#define LORA_JOIN_TRIES 5
// Attention! The app key is defined in a separate lora_key.h file

#if STATE_BASE_ADDR % EEPROM_PAGE_SIZE != 0
#error "STATE_BASE_ADDR must be page-aligned"
#endif
