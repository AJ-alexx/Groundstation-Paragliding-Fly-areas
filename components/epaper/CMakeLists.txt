idf_component_register(SRCS "EPD_7in5_V2.c" "epaper_hal.c"
                       INCLUDE_DIRS "." REQUIRES esp_driver_spi esp_driver_gpio esp_timer)
