#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef uint8_t UBYTE;
typedef uint16_t UWORD;
typedef uint32_t UDOUBLE;

#define EPD_RST_PIN 6
#define EPD_DC_PIN 5
#define EPD_CS_PIN 4
#define EPD_BUSY_PIN 44

void DEV_Digital_Write(int pin, int value);
int DEV_Digital_Read(int pin);
void DEV_Delay_ms(uint32_t ms);
void DEV_SPI_WriteByte(UBYTE value);
void DEV_SPI_Write_nByte(UBYTE* data, UDOUBLE size);
bool DEV_WaitReady(void);
bool flat_epaper_init(void);
bool flat_epaper_present(uint8_t* pixels, bool full);
void flat_epaper_sleep(void);
