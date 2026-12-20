#include "bd_fwupdate.h"
#include "bd_state.h"
#include "esp_log.h"

void bd_fwupdate_check(bool) {
  force_update_check = false;
  update_available = false;
}

bool bd_fwupdate_install() {
  ESP_LOGE("update", "Original firmware updates are disabled on XIAO. Use the USB all-in-one image.");
  return false;
}

String bd_fwupdate_channels_json() { return "{\"update_channels\":[]}"; }
