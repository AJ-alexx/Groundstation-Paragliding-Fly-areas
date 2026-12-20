#include "bd_migrate.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include <stdlib.h>

void bd_migrate_layout_if_needed() {
  const esp_partition_t* app = esp_ota_get_running_partition();
  const esp_partition_t* web = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "www");
  if (!app || app->size != 0x280000 || !web ||
      web->address != 0x520000 || web->size != 0x80000) {
    ESP_LOGE("layout", "Wrong partition layout: flash xiao-flat-all-in-one.bin at 0x0 over USB.");
    abort();
  }
}
