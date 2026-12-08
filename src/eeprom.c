#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#include "eeprom.h"
#include "config.h"
#include "pins.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

bool eepromWriteByte(uint16_t address, uint8_t value)
{
    return eepromWrite(address, &value, 1);
}

bool eepromReadByte(uint16_t address, uint8_t *value)
{
    return eepromRead(address, value, 1);
}

void eepromInit(void)
{
    i2c_init(EEPROM_I2C, EEPROM_BAUD);
    gpio_set_function(EEPROM_SDA, GPIO_FUNC_I2C);
    gpio_set_function(EEPROM_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(EEPROM_SDA);
    gpio_pull_up(EEPROM_SCL);
}

bool eepromWrite(uint16_t addr, const void *data, size_t len)
{
    uint8_t buf[2 + EEPROM_PAGE_SIZE] = {addr >> 8, addr & 0xFF};
    if (len == 0 || addr >= EEPROM_SIZE || len > EEPROM_PAGE_SIZE - (addr % EEPROM_PAGE_SIZE)) {
        return false;
    }
    memcpy(buf + 2, data, len);
    int n = i2c_write_timeout_us(EEPROM_I2C, EEPROM_ADDR, buf, 2 + len, false, 20000);
    sleep_ms(EEPROM_WRITE_MS); // chip ignores us while it stores the data
    return n == (int)(2 + len);
}

bool eepromRead(uint16_t addr, void *data, size_t len)
{
    if (addr >= EEPROM_SIZE || len > (size_t)(EEPROM_SIZE - addr)) return false;
    uint8_t buf[2] = {addr >> 8, addr & 0xFF};
    // true = no STOP, the read continues the same transaction
    if (i2c_write_timeout_us(EEPROM_I2C, EEPROM_ADDR, buf, 2, true, 20000) != 2) {
        return false;
    }
    int n = i2c_read_timeout_us(EEPROM_I2C, EEPROM_ADDR, data, len, false, 20000);
    return n == (int)len;
}
