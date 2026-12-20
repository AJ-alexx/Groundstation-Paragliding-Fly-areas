#pragma once

#include "esp_task_wdt.h"

inline void bd_watchdog_subscribe() {
  ESP_ERROR_CHECK(esp_task_wdt_add(nullptr));
}

inline void bd_watchdog_feed() {
  ESP_ERROR_CHECK(esp_task_wdt_reset());
}

