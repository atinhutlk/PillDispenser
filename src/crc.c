#include <stdint.h>
#include <stddef.h>

uint16_t crc16(const uint8_t *p, size_t len)
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        uint8_t x = crc >> 8 ^ *p++;
        x ^= x >> 4;
        crc = (crc << 8) ^ (uint16_t)(x << 12) ^ (uint16_t)(x << 5) ^ x;
    }
    return crc;
}
