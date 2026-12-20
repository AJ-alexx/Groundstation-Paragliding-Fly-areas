#include "DEV_Config.h"
#include "EPD_7in5_V2.h"

#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static spi_device_handle_t panel;
static bool failed;
static bool started;

void DEV_Digital_Write(int pin, int value) { gpio_set_level(pin, value); }
int DEV_Digital_Read(int pin) { return gpio_get_level(pin); }
void DEV_Delay_ms(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms ? ms : 1)); }

void DEV_SPI_Write_nByte(UBYTE* data, UDOUBLE size) {
  if (failed || !panel) return;
  while (size) {
    uint8_t block[256] __attribute__((aligned(4)));
    size_t count = size < sizeof(block) ? size : sizeof(block);
    memcpy(block, data, count);
    spi_transaction_t transaction = {.length = count * 8, .tx_buffer = block};
    esp_err_t error = spi_device_polling_transmit(panel, &transaction);
    if (error != ESP_OK) {
      ESP_LOGE("epaper", "SPI failed: %s", esp_err_to_name(error));
      failed = true;
      return;
    }
    data += count;
    size -= count;
  }
}

void DEV_SPI_WriteByte(UBYTE value) { DEV_SPI_Write_nByte(&value, 1); }

bool DEV_WaitReady(void) {
  int64_t start = esp_timer_get_time();
  while (!failed && !gpio_get_level(EPD_BUSY_PIN)) {
    if (esp_timer_get_time() - start > 10000000) {
      ESP_LOGE("epaper", "BUSY timeout: check Waveshare V2 wiring and 3.3V supply");
      failed = true;
    }
    DEV_Delay_ms(5);
  }
  return !failed;
}

bool flat_epaper_init(void) {
  failed = false;
  if (!started) {
    const int outputs[] = {EPD_CS_PIN, EPD_DC_PIN, EPD_RST_PIN, 1, 2};
    for (unsigned i = 0; i < sizeof(outputs)/sizeof(outputs[0]); ++i) {
      gpio_reset_pin(outputs[i]);
      gpio_set_direction(outputs[i], GPIO_MODE_OUTPUT);
      gpio_sleep_sel_dis(outputs[i]);
    }
    gpio_set_level(EPD_CS_PIN, 1);
    gpio_set_direction(EPD_BUSY_PIN, GPIO_MODE_INPUT);
    gpio_pulldown_en(EPD_BUSY_PIN);
    gpio_sleep_sel_dis(EPD_BUSY_PIN);
    spi_bus_config_t bus = {
        .mosi_io_num = 2, .miso_io_num = -1, .sclk_io_num = 1,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 256};
    esp_err_t error = spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO);
    if (error != ESP_OK) {
      ESP_LOGE("epaper", "SPI3 initialization failed: %s", esp_err_to_name(error));
      return false;
    }
    spi_device_interface_config_t device = {
        .clock_speed_hz = 4000000, .mode = 0, .spics_io_num = -1, .queue_size = 1};
    error = spi_bus_add_device(SPI3_HOST, &device, &panel);
    if (error != ESP_OK) {
      ESP_LOGE("epaper", "SPI3 device failed: %s", esp_err_to_name(error));
      spi_bus_free(SPI3_HOST);
      return false;
    }
    started = true;
  }
  EPD_7IN5_V2_Init();
  return !failed;
}

bool flat_epaper_present(uint8_t* pixels, bool full) {
  if (failed || !started) return false;
  if (full) {
    EPD_7IN5_V2_Init();
    if (!failed) EPD_7IN5_V2_Display(pixels);
  } else {
    EPD_7IN5_V2_Init_Part();
    // Partial mode expects 1 = white, unlike the full driver's inverted new RAM.
    if (!failed) EPD_7IN5_V2_Display_Part(pixels, 0, 0, 800, 480);
  }
  return !failed;
}

void flat_epaper_sleep(void) {
  if (started && !failed) EPD_7IN5_V2_Sleep();
}
