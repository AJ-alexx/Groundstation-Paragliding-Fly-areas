#include "EPD_7in5_V2.h"

#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "epaper_present.inc"

static int data_mode;
static UBYTE command;
static UBYTE old_image[48000], new_image[48000];
static size_t old_size, new_size;
static unsigned refreshes;
static unsigned poweroffs, poweroff_waits;
static bool fail_poweroff;

void DEV_Digital_Write(int pin, int value) {
    if (pin == EPD_DC_PIN) data_mode = value;
}

void DEV_Delay_ms(uint32_t ms) { (void)ms; }
bool DEV_WaitReady(void) {
    if (command == 0x02) {
        ++poweroff_waits;
        if (fail_poweroff) {
            failed = true;
            return false;
        }
    }
    return true;
}

void DEV_SPI_WriteByte(UBYTE value) {
    if (!data_mode) {
        command = value;
        if (command == 0x12) ++refreshes;
        if (command == 0x02) ++poweroffs;
    }
}

void DEV_SPI_Write_nByte(UBYTE* data, UDOUBLE size) {
    assert(data_mode);
    if (command == 0x10) {
        assert(old_size + size <= sizeof(old_image));
        memcpy(old_image + old_size, data, size);
        old_size += size;
    } else if (command == 0x13) {
        assert(new_size + size <= sizeof(new_image));
        memcpy(new_image + new_size, data, size);
        new_size += size;
    }
}

int main(void) {
    UBYTE expected[48000], pixels[48000];
    for (int dark = 0; dark < 2; ++dark) {
        memset(expected, dark ? 0x00 : 0xff, sizeof(expected));
        expected[0] = 0x81;
        expected[100] = 0x5a;
        expected[47999] = 0x7e;
        for (unsigned frame = 0; frame < 25; ++frame) {
            const bool full = frame % 12 == 0;
            memcpy(pixels, expected, sizeof(pixels));
            old_size = new_size = refreshes = poweroffs = poweroff_waits = 0;
            assert(flat_epaper_present(pixels, full));
            assert(refreshes == 1 && new_size == sizeof(expected));
            assert(poweroffs == 1 && poweroff_waits == 1 && command == 0x02);
            if (full) {
                assert(old_size == sizeof(expected));
                assert(!memcmp(old_image, expected, sizeof(expected)));
                // Full mode uses inverted new RAM; partial mode uses 1 = white.
                for (size_t i = 0; i < sizeof(expected); ++i)
                    assert(new_image[i] == (UBYTE)(expected[i] ^ 0xffu));
            } else {
                assert(old_size == 0);
                assert(!memcmp(new_image, expected, sizeof(expected)));
                assert(!memcmp(pixels, expected, sizeof(expected)));
            }
        }
    }
    old_size = new_size = 0;
    fail_poweroff = true;
    assert(!flat_epaper_present(pixels, false));
}
