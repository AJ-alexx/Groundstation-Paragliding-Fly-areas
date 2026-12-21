#include "display_gs.h"

#include <Preferences.h>
#include <Adafruit_GFX.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <new>
#include <string.h>
#include <time.h>
#include <type_traits>
#include "bd_state.h"
#include "bd_web.h"
#include "bd_ntfy.h"
#include "bd_net.h"
#include "bd_night.h"
#include "bd_power.h"
#include "bd_radio.h"
#include "bd_stats.h"
#include "forecast.h"
#include "widgets.h"
#include "ogn.h"
#include "maps.h"
#include "dhv.h"
#include "sites.h"
#include "widget_svg.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_pm.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "display_model.h"
#include "display_render.h"
#include "loading_screen.h"
#include "types.h"

extern "C" {
#include "DEV_Config.h"
}

static_assert(MAX_DEVICES <= flat::MAX_TARGETS && MAX_DEVICES <= flat::MAX_WEATHER,
              "Increase display snapshot capacities when increasing MAX_DEVICES.");
static_assert(std::is_trivially_copyable<flat::Snapshot>::value,
              "Display snapshots are copied through a FreeRTOS queue.");

struct LegacyDisplayConfig {
  uint32_t version;
  bool enabled;
  flat::Favorite favorites[6];
};
struct LegacyDisplayConfigV2 {
  uint32_t version;
  bool enabled;
  flat::Favorite favorites[6];
  char title[33];
  uint8_t protocols, targetTypes;
  bool favoritesOnly, radarWeather;
};
struct LegacyDisplayConfigV3 {
  uint32_t version;
  bool enabled;
  flat::Favorite favorites[6];
  char title[33];
  uint8_t protocols, targetTypes;
  bool favoritesOnly, radarWeather;
  struct {
    flat::WidgetConfig slots[flat::MAX_WIDGETS];
    uint16_t intervalSeconds;
    uint8_t radarSlot;
    bool grid, forecast;
  } widgets;
};
struct LegacyDisplayConfigV5 {
  uint32_t version;
  bool enabled;
  flat::Favorite favorites[6];
  char title[33];
  uint8_t protocols, targetTypes;
  bool favoritesOnly, radarWeather;
  flat::WidgetSettings widgets;
  flat::DisplayBackground background;
};
struct LegacyDisplayConfigV8 {
  uint32_t version;
  bool enabled;
  flat::Favorite favorites[6];
  char title[33];
  uint8_t protocols, targetTypes;
  bool favoritesOnly, radarWeather;
  flat::WidgetSettings widgets;
  flat::DisplayBackground background;
  flat::OgnFavorite ogn[6];
};

class PanelCanvas : public Adafruit_GFX {
 public:
  explicit PanelCanvas(uint8_t* pixels) : Adafruit_GFX(800, 480), pixels_(pixels) {}
  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (x < 0 || y < 0 || x >= 800 || y >= 480) return;
    uint8_t& byte = pixels_[y * 100 + x / 8];
    const uint8_t mask = 0x80 >> (x % 8);
    if (color) byte |= mask;
    else byte &= ~mask;
  }
 private:
  uint8_t* pixels_;
};
static flat::DisplayConfig panelConfig;
struct PanelMemory {
  flat::Snapshot frame, publish;
  flat::TrailHistory trails;
  uint8_t queued[sizeof(flat::Snapshot)];
};
static PanelMemory* panelMemory = nullptr;
static StaticQueue_t panelQueueControl;
static StaticSemaphore_t panelPublishControl;
static SemaphoreHandle_t panelPublishMutex = nullptr;
static SemaphoreHandle_t panelConfigMutex = nullptr;
static QueueHandle_t panelQueue = nullptr;
static TaskHandle_t panelTaskHandle = nullptr;
static portMUX_TYPE panelStatusMux = portMUX_INITIALIZER_UNLOCKED;
enum class PanelState { Starting, Off, Updating, Ready, Error };
static PanelState panelState = PanelState::Starting;
// Dashboard mirror of the OGN favourites page: how many favourites the
// display currently shows from OGN, of how many switched-on ones. Two bytes
// of internal RAM, written per published snapshot under panelStatusMux.
static uint8_t ognShownCount = 0;
static uint8_t ognEnabledCount = 0;

bool displayTrackingActive() {
  portENTER_CRITICAL(&panelStatusMux);
  const bool ognActive = ognShownCount != 0;
  portEXIT_CRITICAL(&panelStatusMux);
  if (ognActive) return true;
  const uint32_t now = millis();
  bool active = false;
  store_lock();
  for (int i = 0; i < MAX_DEVICES && !active; ++i) {
    const trackingData& target = trackingStore[i];
    active = flat::targetFresh(target.received, target.receivedMs, now);
  }
  store_unlock();
  return active;
}
static uint32_t panelConfigRevision = 1;
static uint32_t publishedRevision = 0;
static constexpr gpio_num_t PAGE_BUTTON_PIN = GPIO_NUM_3;
static TaskHandle_t pageButtonTask = nullptr;
static bool pageButtonEvent = false;
static bool pageButtonLocked = true;
static bool pageButtonBlocked = false;
static QueueHandle_t pageButtonQueue = nullptr;

static void setPageButtonLocked(bool locked) {
  portENTER_CRITICAL(&panelStatusMux);
  pageButtonLocked = locked;
  if (locked && pageButtonEvent) pageButtonBlocked = true;
  portEXIT_CRITICAL(&panelStatusMux);
}

static void IRAM_ATTR pageButtonIsr(void*) {
  gpio_intr_disable(PAGE_BUTTON_PIN);
  portENTER_CRITICAL_ISR(&panelStatusMux);
  pageButtonEvent = true;
  if (pageButtonLocked) pageButtonBlocked = true;
  portEXIT_CRITICAL_ISR(&panelStatusMux);
  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(pageButtonTask, &woken);
  portYIELD_FROM_ISR(woken);
}

void displayButtonStart(void* task) {
  if (!task || pageButtonTask) return;
  pageButtonQueue = xQueueCreate(16, sizeof(flat::PageButtonAction));
  if (!pageButtonQueue) {
    ESP_LOGE("epaper", "Cannot allocate page button queue");
    return;
  }
  gpio_reset_pin(PAGE_BUTTON_PIN);
  gpio_config_t config = {};
  config.pin_bit_mask = 1ULL << PAGE_BUTTON_PIN;
  config.mode = GPIO_MODE_INPUT;
  config.pull_up_en = GPIO_PULLUP_ENABLE;
  config.intr_type = GPIO_INTR_DISABLE;
  esp_err_t err = gpio_config(&config);
  pageButtonTask = static_cast<TaskHandle_t>(task);
  if (err == ESP_OK) {
    err = gpio_isr_handler_add(PAGE_BUTTON_PIN, pageButtonIsr, nullptr);
    if (err == ESP_ERR_INVALID_STATE) {
      err = gpio_install_isr_service(0);
      if (err == ESP_OK)
        err = gpio_isr_handler_add(PAGE_BUTTON_PIN, pageButtonIsr, nullptr);
    }
  }
  if (err == ESP_OK) err = gpio_sleep_sel_dis(PAGE_BUTTON_PIN);
  if (err == ESP_OK) err = gpio_wakeup_enable(PAGE_BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
  if (err == ESP_OK) err = esp_sleep_enable_gpio_wakeup();
  if (err == ESP_OK) err = gpio_set_intr_type(PAGE_BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
  if (err == ESP_OK) err = gpio_intr_enable(PAGE_BUTTON_PIN);
  if (err != ESP_OK) {
    gpio_intr_disable(PAGE_BUTTON_PIN);
    gpio_isr_handler_remove(PAGE_BUTTON_PIN);
    gpio_wakeup_disable(PAGE_BUTTON_PIN);
    pageButtonTask = nullptr;
    vQueueDelete(pageButtonQueue);
    pageButtonQueue = nullptr;
    ESP_LOGE("epaper", "GPIO3 page button setup failed: %s", esp_err_to_name(err));
  }
}

bool displayButtonPoll() {
  static flat::PageButton button;
  static flat::LoadingButtonGate gate;
  portENTER_CRITICAL(&panelStatusMux);
  const bool pending = pageButtonEvent;
  const bool locked = pageButtonLocked || pageButtonBlocked;
  portEXIT_CRITICAL(&panelStatusMux);
  if (!pending) return false;
  const flat::PageButtonAction action = button.poll(gpio_get_level(PAGE_BUTTON_PIN) == 0,
                                                   millis());
  const bool accepted = gate.accept(locked, button.active());
  if (accepted && action != flat::PageButtonAction::None &&
      xQueueSend(pageButtonQueue, &action, 0) != pdTRUE)
    ESP_LOGW("epaper", "Page button queue full; command not accepted");
  portENTER_CRITICAL(&panelStatusMux);
  if (!button.active()) {
    pageButtonEvent = false;
    pageButtonBlocked = false;
  }
  portEXIT_CRITICAL(&panelStatusMux);
  if (!button.active()) {
    const esp_err_t err = gpio_intr_enable(PAGE_BUTTON_PIN);
    if (err != ESP_OK)
      ESP_LOGE("epaper", "GPIO3 page button rearm failed: %s", esp_err_to_name(err));
  }
  return button.active();
}

static void setPanelState(PanelState state) {
  portENTER_CRITICAL(&panelStatusMux);
  panelState = state;
  portEXIT_CRITICAL(&panelStatusMux);
}

// 800x480 1-bit images, row-major, MSB first, 1 = white: the panel
// framebuffer format. They are linked gzip-compressed (about 30 % smaller,
// lossless) so the application fits its partition; tools/pack_group_images.py
// packs them from the *_image.inc files.
#include "packed_images.inc"
struct PackedImage {
  const uint8_t* data;
  size_t size;
};
#define PACKED_IMAGE(name) PackedImage{name##Gz, sizeof(name##Gz)}
// Expands an image into the framebuffer. A failure (no PSRAM for the
// temporary copy) leaves a white page; the caller still draws its caption.
static bool unpackImage(uint8_t* pixels, const PackedImage& image) {
  size_t size = 0;
  uint8_t* expanded = flat::inflateMapGzip(image.data, image.size, size);
  const bool ok = expanded && size == 48000;
  if (ok) memcpy(pixels, expanded, 48000);
  else {
    memset(pixels, 0xFF, 48000);
    ESP_LOGE("epaper", "Image could not be unpacked (PSRAM?)");
  }
  heap_caps_free(expanded);
  return ok;
}
// Closed page groups (flat::GROUP_* bits), kept in NVS across restarts.
static uint8_t storedClosedGroups = 0;
// Page groups switched on in the settings (flat::GROUP_* bits), NVS key
// "enabled". A device whose display was set up before the switches existed
// has no such key and starts with every group off.
static uint8_t storedEnabledGroups = flat::GROUP_ALL;
static const struct {
  const char* field;
  uint8_t group;
} kGroupFields[] = {
    {"displayGroupReception", flat::GROUP_RECEPTION},
    {"displayGroupStations", flat::GROUP_STATIONS},
    {"displayGroupWeather", flat::GROUP_WEATHER},
    {"displayGroupSites", flat::GROUP_SITES},
    {"displayGroupCompass", flat::GROUP_COMPASS},
    {"displayGroupDhv", flat::GROUP_DHV}};

static void logSitesMemory(const char* phase) {
  const uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  const uint32_t external = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  ESP_LOGI("sites", "%s: internal free/min/largest=%u/%u/%u; PSRAM=%u/%u/%u; epaper stack min=%u",
           phase, unsigned(heap_caps_get_free_size(internal)),
           unsigned(heap_caps_get_minimum_free_size(internal)),
           unsigned(heap_caps_get_largest_free_block(internal)),
           unsigned(heap_caps_get_free_size(external)),
           unsigned(heap_caps_get_minimum_free_size(external)),
           unsigned(heap_caps_get_largest_free_block(external)),
           unsigned(uxTaskGetStackHighWaterMark(nullptr)));
}

static void runPanel(void*) {
  flat::Snapshot& frame = panelMemory->frame;
  bool initialized = false, faulted = false;
  bool noticeShown = false;
  bool clockShown = false;
  int64_t clockMinute = -1;
  flat::DisplayBackgroundState background;
  flat::PageNavigation navigation;
  navigation.setClosedGroups(storedClosedGroups);
  flat::RefreshRequest refresh;
  flat::LoadingScreen loading;
  loading.start(millis(), true);
  setPageButtonLocked(true);
  bool haveFrame = false;
  flat::SitesPageTimer sitesTimer;
  flat::DisplayPageKind imageOnPanel = flat::DisplayPageKind::Empty;
  int imageVariantOnPanel = 0;
  uint64_t imageSitesSignatureOnPanel = 0;
  flat::ReceptionHeader lastHeader;
  uint64_t lastSignature = 0;
  uint32_t noticeRevision = 0;
  float range = 0;
  uint8_t* pixels = static_cast<uint8_t*>(
      heap_caps_malloc(48000, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  esp_pm_lock_handle_t awake = nullptr;
  if (!pixels || esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "epaper", &awake) != ESP_OK) {
    ESP_LOGE("epaper", "Cannot allocate framebuffer or power-management lock");
    free(pixels);
    setPageButtonLocked(false);
    setPanelState(PanelState::Error);
    panelTaskHandle = nullptr;
    vTaskDelete(nullptr);
    return;
  }
  PanelCanvas panel(pixels);
  for (;;) {
    displayTick();
    if (xQueueReceive(panelQueue, &frame, pdMS_TO_TICKS(1000)) != pdTRUE) {
      if (!haveFrame || !loading.timedOut(millis())) continue;
    } else haveFrame = true;
    if (!frame.config.enabled) {
      loading.cancel();
      if (pageButtonQueue) xQueueReset(pageButtonQueue);
      setPageButtonLocked(false);
      mapsRequest(frame);
      if (initialized && !faulted) {
        esp_pm_lock_acquire(awake);
        flat_epaper_sleep();
        esp_pm_lock_release(awake);
      }
      initialized = false;
      faulted = false;
      noticeShown = false;
      clockShown = false;
      background = flat::DisplayBackgroundState();
      sitesTimer = flat::SitesPageTimer();
      imageOnPanel = flat::DisplayPageKind::Empty;
      setPanelState(PanelState::Off);
      continue;
    }
    if (faulted) continue;
    frame.closedGroups = navigation.closedGroups();
    frame.enabledGroups = storedEnabledGroups;
    sitesTimer.update(frame, millis());
    const auto notice = frame.notice;
    const uint32_t sequence = frame.sequence;
    bool buttonChanged = false;
    flat::PageButtonAction action;
    while (pageButtonQueue && xQueueReceive(pageButtonQueue, &action, 0) == pdTRUE) {
      if (loading.active()) continue;
      frame.notice = notice;
      frame.sequence = sequence;
      navigation.apply(frame, action, true);
      buttonChanged = true;
    }
    if (!buttonChanged) navigation.apply(frame);
    // "Jetzt aktualisieren": only marks the sources as due. They fetch in
    // their own tasks with all their guards; nothing is fetched from here.
    const auto refreshPending = []() {
      return uint8_t((forecastRefreshPending() ? flat::REFRESH_WEATHER : 0) |
                     (sitesRefreshPending() ? flat::REFRESH_SITES : 0) |
                     (widgetsRefreshPending() ? flat::REFRESH_WIDGETS : 0) |
                     (dhvRefreshPending() ? flat::REFRESH_DHV : 0));
    };
    if (navigation.takeRefreshRequest() &&
        refresh.request(frame.status.wifiConnected && frame.now > 1700000000, refreshPending())) {
      uint8_t blocked = 0;
      if (!forecastRequestRefresh()) blocked |= flat::REFRESH_WEATHER | flat::REFRESH_SITES;
      widgetsRequestRefresh();
      if (!dhvRequestRefresh()) blocked |= flat::REFRESH_DHV;
      ognRequestReconnect();
      refresh.triggered(blocked);
      loading.start(millis(), false);
      setPageButtonLocked(true);
      if (pageButtonQueue) xQueueReset(pageButtonQueue);
      ESP_LOGI("epaper", "Refresh of the online data requested (blocked sources 0x%X)", blocked);
    }
    const uint8_t pending = refreshPending();
    frame.status.refresh = refresh.status(pending);
    if (navigation.closedGroups() != storedClosedGroups) {
      storedClosedGroups = navigation.closedGroups();
      Preferences storage;
      if (!storage.begin("flat_display", false) ||
          storage.putUChar("groups", storedClosedGroups) != 1)
        ESP_LOGE("epaper", "Cannot store the closed page groups");
      storage.end();
    }
    sitesTimer.update(frame, millis());
    mapsRequest(frame);
    if (loading.active()) {
      bool complete = false;
      if (!loading.needsDraw() && !loading.timedOut(millis())) {
        const bool widgetLocked = widgetsLock(frame);
        const bool dhvLocked = dhvLock(frame);
        const bool widgetReady = widgetLocked && flat::loadingWidgetsReady(frame);
        const bool dhvReady = dhvLocked && flat::loadingDhvReady(frame);
        const bool running = flat::loadingRequestsRunning(frame);
        if (dhvLocked) dhvUnlock();
        if (widgetLocked) widgetsUnlock();
        if (loading.initial()) {
          complete = frame.stationValid && frame.status.wifiConnected &&
              frame.now > 1700000000 && frame.forecast.available &&
              widgetReady && dhvReady &&
              sitesInitialLoadComplete(frame.lat, frame.lon, frame.stationValid);
        } else {
          complete = !pending && widgetReady && dhvReady && !running &&
              forecastRefreshSucceeded() && widgetsRefreshSucceeded(frame.config.widgets) &&
              dhvRefreshSucceeded() &&
              sitesInitialLoadComplete(frame.lat, frame.lon, frame.stationValid, true) &&
              !forecastSiteRequestInProgress();
        }
      }
      if (loading.shouldShow(millis(), complete)) {
        if (loading.needsDraw()) {
          setPanelState(PanelState::Updating);
          esp_pm_lock_acquire(awake);
          if (!initialized) initialized = flat_epaper_init();
          bool shown = initialized;
          if (shown) {
            unpackImage(pixels, PACKED_IMAGE(kStartLoadingImage));
            shown = flat_epaper_present(pixels, true);
          }
          esp_pm_lock_release(awake);
          faulted = !shown;
          if (faulted) {
            ESP_LOGE("epaper", "Display failed while showing loading screen");
            loading.cancel();
            setPageButtonLocked(false);
            setPanelState(PanelState::Error);
          } else {
            loading.drawn();
            imageOnPanel = flat::DisplayPageKind::Empty;
            background = flat::DisplayBackgroundState();
            lastSignature = 0;
            noticeShown = clockShown = false;
            setPanelState(PanelState::Ready);
          }
        }
        continue;
      }
      setPageButtonLocked(false);
    }
    const auto header = flat::receptionHeader(frame);
    const bool headerChanged = header.radarCount != lastHeader.radarCount ||
        strcmp(header.ognNames, lastHeader.ognNames);
    const uint32_t now = millis();
    const auto pageKind = flat::displayPage(frame).kind;
    const uint8_t pageGroup = flat::displayGroup(pageKind);
    if (!frame.notice.visible && pageGroup) {
      const bool variant = pageKind == flat::DisplayPageKind::SitesIntro ?
          flat::sitesTodayAssessedNoMatch(frame.sites, frame.now) :
          pageKind == flat::DisplayPageKind::DhvIntro ?
          frame.dhv.today == flat::DhvToday::None :
          pageKind == flat::DisplayPageKind::ReceptionIntro && flat::receptionImageActive(frame);
      const bool groupClosed = frame.closedGroups & pageGroup;
      // Nothing checked is said in words; the sitting pilot alone would
      // read like an assessed day without a match.
      const char* note = pageKind == flat::DisplayPageKind::SitesIntro &&
          flat::sitesTodayNoForecast(frame.sites) ? "Keine Prognosedaten" : nullptr;
      const int imageVariant = (variant ? 1 : 0) | (groupClosed ? 2 : 0) | (note ? 4 : 0);
      const uint64_t sitesSignature = pageKind == flat::DisplayPageKind::SitesIntro
          ? flat::sitesIntroListSignature(frame.sites, frame.now) : 0;
      // The image itself is unchanged; only the reception notes on it may be.
      const bool sameImage = imageOnPanel == pageKind && imageVariantOnPanel == imageVariant;
      if (sameImage && !headerChanged && sitesSignature == imageSitesSignatureOnPanel) {
        sitesTimer.presented(frame, millis());
        navigation.presented(frame);
        continue;
      }
      setPanelState(PanelState::Updating);
      logSitesMemory("intro");
      esp_pm_lock_acquire(awake);
      if (!initialized) initialized = flat_epaper_init();
      bool shown = initialized;
      if (shown) {
        const PackedImage image = pageKind == flat::DisplayPageKind::DhvIntro ?
            (variant ? PACKED_IMAGE(kDhvXcEmptyImage) : PACKED_IMAGE(kDhvXcIntroImage)) :
            pageKind == flat::DisplayPageKind::ReceptionIntro ?
            (variant ? PACKED_IMAGE(kReceptionActiveImage) : PACKED_IMAGE(kReceptionQuietImage)) :
            pageKind == flat::DisplayPageKind::StationsIntro ?
            PACKED_IMAGE(kWeatherStationsIntroImage) :
            pageKind == flat::DisplayPageKind::WeatherIntro ? PACKED_IMAGE(kWeatherIntroImage) :
            pageKind == flat::DisplayPageKind::CompassIntro ? PACKED_IMAGE(kCompassIntroImage) :
            (variant ? PACKED_IMAGE(kLaunchSitesNoMatchImage) :
                       PACKED_IMAGE(kLaunchSitesIntroImage));
        unpackImage(pixels, image);
        if (pageKind == flat::DisplayPageKind::SitesIntro)
          flat::renderSitesIntroList(panel, frame.sites, frame.now);
        flat::renderGroupLabel(panel, pageGroup, groupClosed, note, &header);
        // A change of the reception notes alone needs no full refresh.
        shown = flat_epaper_present(pixels, !sameImage);
      }
      esp_pm_lock_release(awake);
      faulted = !shown;
      if (faulted) {
        ESP_LOGE("epaper", "Display failed. Check wiring; toggle display off/on to retry.");
        setPanelState(PanelState::Error);
        continue;
      }
      imageOnPanel = pageKind;
      imageVariantOnPanel = imageVariant;
      imageSitesSignatureOnPanel = sitesSignature;
      lastHeader = header;
      sitesTimer.presented(frame, millis());
      navigation.presented(frame);
      background = flat::DisplayBackgroundState();
      lastSignature = 0;
      noticeShown = false;
      clockShown = false;
      setPanelState(PanelState::Ready);
      continue;
    }
    if (noticeShown && frame.notice.visible && noticeRevision == frame.notice.revision &&
        !headerChanged && background.mode == frame.config.background &&
        !background.staticRefreshDue(now)) continue;
    const bool clockVisible = !frame.notice.visible &&
        flat::displayPage(frame).kind == flat::DisplayPageKind::Clock;
    const int64_t minute = frame.now > 1700000000 ? frame.now/60 : 0;
    if (clockShown && clockVisible && clockMinute == minute &&
        !headerChanged && background.mode == frame.config.background &&
        !background.staticRefreshDue(now)) continue;
    setPanelState(PanelState::Updating);
    esp_pm_lock_acquire(awake);
    if (!initialized) {
      initialized = flat_epaper_init();
    }
    const flat::Layout layout = flat::makeLayout(frame, frame.sequence, range);
    range = layout.rangeKm;
    uint64_t signature = 0;
    const uint64_t currentPage = flat::displayPageKey(frame, layout);
    const bool nextDarkBackground = background.choose(frame.config.background, currentPage,
                                                       now);
    const bool fullRefresh = background.fullRefreshDue(now) ||
        background.dark != nextDarkBackground;
    if (initialized) {
      const bool locked = widgetsLock(frame);
      const bool mapLocked = mapsLock(frame);
      const bool dhvLocked = dhvLock(frame);
      flat::renderDisplay(panel, frame, layout);
      if (dhvLocked) dhvUnlock();
      if (mapLocked) mapsUnlock();
      if (locked) widgetsUnlock();
      signature = flat::displayFrameSignature(pixels, frame);
      if (background.shown && background.page == currentPage &&
          background.mode == frame.config.background && signature == lastSignature &&
          !background.staticRefreshDue(now)) {
        esp_pm_lock_release(awake);
        navigation.presented(frame);
        setPanelState(PanelState::Ready);
        continue;
      }
      if (nextDarkBackground)
        for (size_t i = 0; i < 48000; ++i) pixels[i] = ~pixels[i];
      faulted = !flat_epaper_present(pixels, fullRefresh);
    } else faulted = true;
    esp_pm_lock_release(awake);
    if (faulted) {
      ESP_LOGE("epaper", "Display failed. Check wiring; toggle display off/on to retry.");
      setPanelState(PanelState::Error);
    } else {
      background.presented(frame.config.background, currentPage, nextDarkBackground,
                           fullRefresh, millis());
      imageOnPanel = flat::DisplayPageKind::Empty;
      sitesTimer.presented(frame, millis());
      navigation.presented(frame);
      noticeShown = frame.notice.visible;
      clockShown = clockVisible;
      clockMinute = minute;
      lastHeader = header;
      lastSignature = signature;
      noticeRevision = frame.notice.revision;
      setPanelState(PanelState::Ready);
    }
  }
}

void displayBegin(bool resetSettings) {
  dhvBegin(resetSettings);
  sitesBegin(resetSettings);
  panelConfigMutex = xSemaphoreCreateMutex();
  if (!panelConfigMutex) {
    Serial.println("E-Paper: cannot allocate configuration mutex.");
    setPanelState(PanelState::Error);
    return;
  }
  Preferences storage;
  if (!storage.begin("flat_display", false)) {
    Serial.println("E-Paper: cannot open NVS display settings; display unavailable.");
    setPanelState(PanelState::Error);
    return;
  }
  if (!resetSettings && storage.isKey("groups"))
    storedClosedGroups = storage.getUChar("groups", 0) & flat::GROUP_ALL;
  if (!resetSettings && storage.isKey("enabled"))
    storedEnabledGroups = storage.getUChar("enabled", 0) & flat::GROUP_ALL;
  else if (!resetSettings && storage.isKey("config"))
    storedEnabledGroups = 0;  // set up before the group switches: all off until chosen
  if (resetSettings) {
    if (!storage.clear()) Serial.println("E-Paper: resetting NVS settings failed.");
  } else if (storage.isKey("config")) {
    const size_t size = storage.getBytesLength("config");
    bool loaded = false;
    bool oldWidgets = true;
    if (size == sizeof(panelConfig)) {
      loaded = storage.getBytes("config", &panelConfig, sizeof(panelConfig)) == sizeof(panelConfig);
      oldWidgets = panelConfig.version < 10;
      loaded = loaded && (panelConfig.version == 9 || panelConfig.version == 10) &&
          uint8_t(panelConfig.background) <= uint8_t(flat::DisplayBackground::Alternating);
    } else if (size == sizeof(LegacyDisplayConfigV8)) {
      LegacyDisplayConfigV8 legacy;
      if (storage.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
          (legacy.version == 6 || legacy.version == 7 || legacy.version == 8) &&
          uint8_t(legacy.background) <= uint8_t(flat::DisplayBackground::Alternating)) {
        panelConfig.enabled = legacy.enabled;
        std::copy(legacy.favorites, legacy.favorites+6, panelConfig.favorites);
        memcpy(panelConfig.title, legacy.title, sizeof(legacy.title));
        panelConfig.protocols = legacy.protocols;
        panelConfig.targetTypes = legacy.targetTypes;
        panelConfig.favoritesOnly = legacy.favoritesOnly;
        panelConfig.radarWeather = legacy.radarWeather;
        panelConfig.widgets = legacy.widgets;
        panelConfig.background = legacy.background;
        std::copy(legacy.ogn, legacy.ogn+6, panelConfig.ogn);
        if (legacy.version == 6) panelConfig.widgets.clock = false;
        if (legacy.version < 8)
          panelConfig.widgets.hiddenPages = panelConfig.widgets.forecast ? 0 : flat::HIDE_CLOUDS;
        ESP_LOGI("epaper", "Loaded display v6-v8; additional favorites start empty");
        loaded = true;
      }
    } else if (size == sizeof(LegacyDisplayConfigV5)) {
      LegacyDisplayConfigV5 legacy;
      if (storage.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
          (legacy.version == 4 || legacy.version == 5) &&
          uint8_t(legacy.background) <= uint8_t(legacy.version == 4 ?
              flat::DisplayBackground::Black : flat::DisplayBackground::Alternating)) {
        panelConfig.enabled = legacy.enabled;
        std::copy(legacy.favorites, legacy.favorites+6, panelConfig.favorites);
        memcpy(panelConfig.title, legacy.title, sizeof(legacy.title));
        panelConfig.protocols = legacy.protocols;
        panelConfig.targetTypes = legacy.targetTypes;
        panelConfig.favoritesOnly = legacy.favoritesOnly;
        panelConfig.radarWeather = legacy.radarWeather;
        panelConfig.widgets = legacy.widgets;
        panelConfig.widgets.clock = false;
        panelConfig.widgets.hiddenPages = panelConfig.widgets.forecast ? 0 : flat::HIDE_CLOUDS;
        panelConfig.background = legacy.background;
        ESP_LOGI("epaper", "Loaded display v4/v5; OGN favorites start disabled");
        loaded = true;
      }
    } else if (size == sizeof(LegacyDisplayConfigV3)) {
      LegacyDisplayConfigV3 legacy;
      if (storage.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
          legacy.version == 3) {
        panelConfig.enabled = legacy.enabled;
        std::copy(legacy.favorites, legacy.favorites+6, panelConfig.favorites);
        memcpy(panelConfig.title, legacy.title, sizeof(legacy.title));
        panelConfig.protocols = legacy.protocols;
        panelConfig.targetTypes = legacy.targetTypes;
        panelConfig.favoritesOnly = legacy.favoritesOnly;
        panelConfig.radarWeather = legacy.radarWeather;
        std::copy(legacy.widgets.slots, legacy.widgets.slots+flat::MAX_WIDGETS,
                  panelConfig.widgets.slots);
        panelConfig.widgets.intervalSeconds = legacy.widgets.intervalSeconds;
        panelConfig.widgets.radarSlot = legacy.widgets.radarSlot;
        panelConfig.widgets.grid = legacy.widgets.grid;
        panelConfig.widgets.forecast = legacy.widgets.forecast;
        panelConfig.widgets.hiddenPages = panelConfig.widgets.forecast ? 0 : flat::HIDE_CLOUDS;
        ESP_LOGI("epaper", "Loaded display v3; keeping white background and three weather symbols");
        loaded = true;
      }
    } else if (size == sizeof(LegacyDisplayConfigV2)) {
      LegacyDisplayConfigV2 legacy;
      if (storage.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
          legacy.version == 2) {
        panelConfig.enabled = legacy.enabled;
        std::copy(legacy.favorites, legacy.favorites+6, panelConfig.favorites);
        memcpy(panelConfig.title, legacy.title, sizeof(legacy.title));
        panelConfig.protocols = legacy.protocols;
        panelConfig.targetTypes = legacy.targetTypes;
        panelConfig.favoritesOnly = legacy.favoritesOnly;
        panelConfig.radarWeather = legacy.radarWeather;
        ESP_LOGI("epaper", "Loaded display v2; Internet widgets start unconfigured");
        loaded = true;
      }
    } else if (size == sizeof(LegacyDisplayConfig)) {
      LegacyDisplayConfig legacy;
      if (storage.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
          legacy.version == 1) {
        panelConfig.enabled = legacy.enabled;
        std::copy(legacy.favorites, legacy.favorites+6, panelConfig.favorites);
        ESP_LOGI("epaper", "Loaded legacy display favorites; empty title uses station name");
        loaded = true;
      }
    }
    if (!loaded) {
      Serial.println("E-Paper: incompatible NVS settings; using display defaults.");
      panelConfig = flat::DisplayConfig();
    }
    if (loaded && oldWidgets)
      for (auto& widget : panelConfig.widgets.slots) widget.provider = 0;
    panelConfig.version = 10;
    for (flat::Favorite& favorite : panelConfig.favorites) {
      favorite.match[sizeof(favorite.match)-1] = '\0';
      favorite.label[sizeof(favorite.label)-1] = '\0';
    }
    panelConfig.title[sizeof(panelConfig.title)-1] = '\0';
    for (auto& favorite : panelConfig.ogn) {
      favorite.callsign[sizeof(favorite.callsign)-1] = '\0';
      if (favorite.callsign[0] && !flat::validOgnCallsign(favorite.callsign)) {
        ESP_LOGW("epaper", "Invalid saved OGN identity; disabling this favorite's OGN fallback");
        favorite = flat::OgnFavorite();
      }
    }
  }
  storage.end();
  ognConfigure(panelConfig.ogn, panelConfig.enabled);
  void* memory = heap_caps_malloc(sizeof(PanelMemory), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!memory) {
    ESP_LOGE("epaper", "No PSRAM for display snapshots/queue; radio remains active");
    setPanelState(PanelState::Error);
    return;
  }
  panelMemory = new(memory) PanelMemory();
  panelPublishMutex = xSemaphoreCreateMutexStatic(&panelPublishControl);
  panelQueue = xQueueCreateStatic(1, sizeof(flat::Snapshot), panelMemory->queued, &panelQueueControl);
  ESP_LOGI("epaper", "Display snapshots/queue/trails: %u bytes in PSRAM (no internal fallback)",
           unsigned(sizeof(PanelMemory)));
  forecastBegin();
  mapsBegin();
  widgetsBegin();
  if (!panelQueue || xTaskCreatePinnedToCore(runPanel, "epaper", 14336, nullptr, 1,
                                            &panelTaskHandle, 1) != pdPASS) {
    Serial.println("E-Paper: insufficient RAM for queue/task. Radio remains active.");
    setPanelState(PanelState::Error);
  }
}

bool displayIsEnabled() {
  if (!panelConfigMutex) return false;
  xSemaphoreTake(panelConfigMutex, portMAX_DELAY);
  const bool enabled = panelConfig.enabled;
  xSemaphoreGive(panelConfigMutex);
  return enabled;
}

void displaySitesChanged() {
  // Saved launch-site settings reach the panel without the periodic delay.
  if (!panelConfigMutex || xSemaphoreTake(panelConfigMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return;
  ++panelConfigRevision;
  xSemaphoreGive(panelConfigMutex);
}

bool displayWidgetSettings(flat::WidgetSettings& config, bool& enabled) {
  if (!panelConfigMutex || xSemaphoreTake(panelConfigMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return false;
  config = panelConfig.widgets;
  enabled = panelConfig.enabled;
  if (!panelConfig.radarWeather) config.radarSlot = 0;
  xSemaphoreGive(panelConfigMutex);
  return true;
}

void displayReadSettings(JsonDocument& response) {
  if (panelConfigMutex && xSemaphoreTake(panelConfigMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    response["displayEnabled"] = panelConfig.enabled;
    response["displayBackground"] = panelConfig.background == flat::DisplayBackground::Black ?
        "black" : panelConfig.background == flat::DisplayBackground::Alternating ?
        "alternating" : "white";
    response["forecastView"] = static_cast<int>(panelConfig.widgets.forecastView);
    response["displayTitle"] = panelConfig.title;
    response["displayFanet"] = bool(panelConfig.protocols & 1);
    response["displayFlarm"] = bool(panelConfig.protocols & 2);
    response["displayAdsl"] = bool(panelConfig.protocols & 4);
    response["displayParagliders"] = bool(panelConfig.targetTypes & 1);
    response["displayAircraft"] = bool(panelConfig.targetTypes & 2);
    response["displayPedestrians"] = bool(panelConfig.targetTypes & 4);
    response["displayOtherTargets"] = bool(panelConfig.targetTypes & 8);
    response["displayFavoritesOnly"] = panelConfig.favoritesOnly;
    response["displayRadarWeather"] = panelConfig.radarWeather;
    response["widgetRadar"] = panelConfig.widgets.radarSlot;
    response["widgetGrid"] = panelConfig.widgets.grid;
    response["widgetForecast"] = panelConfig.widgets.forecast;
    response["displayClouds"] = !(panelConfig.widgets.hiddenPages & flat::HIDE_CLOUDS);
    for (const auto& entry : kGroupFields)
      response[entry.field] = bool(storedEnabledGroups & entry.group);
    response["displayClock"] = panelConfig.widgets.clock;
    response["widgetInterval"] = panelConfig.widgets.intervalSeconds;
    for (int i = 0; i < flat::MAX_WIDGETS; ++i) {
      const auto& widget = panelConfig.widgets.slots[i];
      response[String("widgetId")+(i+1)] = widget.station ? String(widget.station) : String("");
      response[String("widgetProvider")+(i+1)] = widget.provider;
      response[String("widgetStyle")+(i+1)] = widget.style;
      response[String("widgetMinutes")+(i+1)] = widget.minutes;
      response[String("widgetUnit")+(i+1)] = widget.unit;
      response[String("widgetTimezone")+(i+1)] = widget.timezone;
      response[String("widgetPage")+(i+1)] = true;
    }
    for (int i = 0; i < flat::FAVORITES; ++i) {
      response[String("displayFavorite") + (i+1)] = panelConfig.favorites[i].match;
      response[String("displayLabel") + (i+1)] = panelConfig.favorites[i].label;
      response[String("displayOgn") + (i+1)] = panelConfig.ogn[i].enabled;
      response[String("displayOgnId") + (i+1)] = panelConfig.ogn[i].callsign;
    }
    xSemaphoreGive(panelConfigMutex);
  }
  displayReadStatus(response);
}

void displayReadStatus(JsonDocument& response) {
  portENTER_CRITICAL(&panelStatusMux);
  const PanelState state = panelState;
  const uint8_t ognShown = ognShownCount, ognEnabled = ognEnabledCount;
  portEXIT_CRITICAL(&panelStatusMux);
  const char* status = state == PanelState::Off ? "Aus (letztes Bild bleibt sichtbar)" :
      state == PanelState::Updating ? "Bild wird aktualisiert" :
      state == PanelState::Ready ? "Aktiv - Waveshare 7.5 V2" :
      state == PanelState::Error ? "Fehler - seriellen Monitor und Verkabelung pruefen" : "Startet";
  response["displayStatus"] = status;
  response["ognFavorites"] = ognShown;
  response["ognFavoritesEnabled"] = ognEnabled;
  char ognStatus[96];
  ognRead(nullptr, ognStatus, sizeof(ognStatus));
  response["ognStatus"] = ognStatus;
  settings_lock();
  const double latitude = settings.latitude, longitude = settings.longitude;
  settings_unlock();
  flat::Forecast forecast;
  forecastRead(forecast, latitude, longitude);
  int cloudPeriods = 0;
  for (const auto& day : forecast.days) {
    for (const auto& clouds : day.clouds)
      cloudPeriods += clouds.valid[0] && clouds.valid[1] && clouds.valid[2];
  }
  char modelStatus[48], siteNote[112], forecastStatus[320];
  snprintf(modelStatus, sizeof(modelStatus), "Modelldaten: Wolken %d/18 Zeitpunkte", cloudPeriods);
  forecastSiteNote(siteNote, sizeof(siteNote));
  // The station forecast first, then why a launch-site forecast is missing.
  snprintf(forecastStatus, sizeof(forecastStatus), "%s%s%s",
           forecast.fetching ? "Wetter- und Wolkenmodelle werden geladen" :
           forecast.error[0] ? forecast.error :
           forecast.stale ? "Vorhersage veraltet (>3 Stunden)" : modelStatus,
           siteNote[0] ? " | Gel\u00e4nde-Ortsprognose: " : "", siteNote);
  response["forecastStatus"] = forecastStatus;
}

bool displaySaveSettings(JsonVariantConst request, String& error) {
  if (!panelTaskHandle || !panelConfigMutex) {
    error = "Display konnte nicht gestartet werden. Seriellen Monitor pruefen.";
    return false;
  }
  if (!request["displayEnabled"].is<bool>()) {
    error = "Display-Schalter fehlt oder ist ungueltig.";
    return false;
  }
  flat::DisplayConfig next;
  next.enabled = request["displayEnabled"].as<bool>();
  if (!request["displayBackground"].is<const char*>() ||
      (strcmp(request["displayBackground"].as<const char*>(), "black") &&
       strcmp(request["displayBackground"].as<const char*>(), "white") &&
       strcmp(request["displayBackground"].as<const char*>(), "alternating"))) {
    error = "Display-Hintergrund muss white, black oder alternating sein.";
    return false;
  }
  if (!request["forecastView"].is<int>() || request["forecastView"].as<int>() < 0 ||
      request["forecastView"].as<int>() > 2) {
    error = "Wetteransicht: 0 = Tagesansicht, 1 = beide, 2 = morgens/mittags/abends.";
    return false;
  }
  const char* background = request["displayBackground"].as<const char*>();
  next.background = !strcmp(background, "black") ? flat::DisplayBackground::Black :
      !strcmp(background, "alternating") ? flat::DisplayBackground::Alternating :
      flat::DisplayBackground::White;
  next.widgets.forecastView = static_cast<flat::ForecastView>(request["forecastView"].as<int>());
  if (!request["displayClock"].isNull() && !request["displayClock"].is<bool>()) {
    error = "Uhrseite: Schalter muss ein oder aus sein.";
    return false;
  }
  next.widgets.clock = request["displayClock"].as<bool>();
  if (!request["displayTitle"].is<const char*>()) {
    error = "Displaytitel fehlt oder ist ungueltig.";
    return false;
  }
  String title = request["displayTitle"].as<String>();
  title.trim();
  if (title.length() >= sizeof(next.title)) {
    error = "Displaytitel: maximal 32 UTF-8-Bytes.";
    return false;
  }
  memcpy(next.title, title.c_str(), title.length()+1);
  const char* filters[] = {"displayFanet", "displayFlarm", "displayAdsl", "displayParagliders",
      "displayAircraft", "displayPedestrians", "displayOtherTargets", "displayFavoritesOnly",
      "displayRadarWeather"};
  for (const char* field : filters) {
    if (!request[field].is<bool>()) {
      error = "Bitte alle Displayfilter uebertragen.";
      return false;
    }
  }
  next.protocols = (request["displayFanet"].as<bool>() ? 1 : 0) |
      (request["displayFlarm"].as<bool>() ? 2 : 0) | (request["displayAdsl"].as<bool>() ? 4 : 0);
  next.targetTypes = (request["displayParagliders"].as<bool>() ? 1 : 0) |
      (request["displayAircraft"].as<bool>() ? 2 : 0) |
      (request["displayPedestrians"].as<bool>() ? 4 : 0) |
      (request["displayOtherTargets"].as<bool>() ? 8 : 0);
  next.favoritesOnly = request["displayFavoritesOnly"].as<bool>();
  next.radarWeather = request["displayRadarWeather"].as<bool>();
  if (!request["widgetRadar"].is<int>() || request["widgetRadar"].as<int>() < 0 ||
      request["widgetRadar"].as<int>() > flat::MAX_WIDGETS ||
      !request["widgetInterval"].is<int>() || request["widgetInterval"].as<int>() < 10 ||
      request["widgetInterval"].as<int>() > 120 || request["widgetInterval"].as<int>() % 10 ||
      !request["widgetGrid"].is<bool>() || !request["widgetForecast"].is<bool>()) {
    error = "Widget-Auswahl 0-12, Wechselzeit 10-120 Sekunden in 10er-Schritten.";
    return false;
  }
  next.widgets.radarSlot = request["widgetRadar"].as<int>();
  next.widgets.intervalSeconds = request["widgetInterval"].as<int>();
  next.widgets.grid = request["widgetGrid"].as<bool>();
  next.widgets.forecast = request["widgetForecast"].as<bool>();
  for (const char* field : {"displayClouds", "displaySitesRose", "displaySitesIntro", "displayDhvIntro"}) {
    if (!request[field].isUnbound() && !request[field].is<bool>()) {
      error = "Displayseiten: Schalter muss ein oder aus sein.";
      return false;
    }
  }
  for (int i = 0; i < flat::MAX_WIDGETS; ++i) {
    const String number = String(i+1);
    auto& widget = next.widgets.slots[i];
    if (!request["widgetProvider"+number].isUnbound() &&
        (!request["widgetProvider"+number].is<int>() ||
         request["widgetProvider"+number].as<int>() < 0 ||
         request["widgetProvider"+number].as<int>() > 2)) {
      error = "Widget: ungueltiger Anbieter.";
      return false;
    }
    widget.provider = request["widgetProvider"+number].isUnbound()
        ? 0 : request["widgetProvider"+number].as<int>();
    if (!request["widgetId"+number].is<const char*>() ||
        !request["widgetTimezone"+number].is<const char*>() ||
        !request["widgetStyle"+number].is<int>() || !request["widgetUnit"+number].is<int>() ||
        !request["widgetMinutes"+number].is<int>()) {
      error = "Bitte alle zwoelf Widget-Konfigurationen uebertragen.";
      return false;
    }
    String id = request["widgetId"+number].as<String>();
    String zone = request["widgetTimezone"+number].as<String>();
    id.trim();
    zone.trim();
    if ((!id.isEmpty() && !flat::widgetStationId(id.c_str(), widget.station)) ||
        !flat::validTimezone(zone.c_str())) {
      error = "Widget: numerische Stations-ID (z.B. w47800) und gueltige IANA-Zeitzone angeben.";
      return false;
    }
    const int style = request["widgetStyle"+number].as<int>();
    const int unit = request["widgetUnit"+number].as<int>();
    const int minutes = request["widgetMinutes"+number].as<int>();
    if (style < 0 || style > 3 || unit < 0 || unit > 2 || minutes < 30 ||
        minutes > 360 || minutes % 30) {
      error = "Widget: Verlauf/Windrose, gueltige Einheit und 30-360 Minuten in 30er-Schritten.";
      return false;
    }
    widget.style = style;
    widget.unit = unit;
    widget.minutes = minutes;
    if (!request["widgetPage"+number].isNull() && !request["widgetPage"+number].is<bool>()) {
      error = "Widget: das veraltete Seitenfeld muss ein boolescher Wert sein.";
      return false;
    }
    widget.page = true;
    memcpy(widget.timezone, zone.c_str(), zone.length()+1);
  }
  if (next.widgets.radarSlot &&
      !next.widgets.slots[next.widgets.radarSlot-1].station) {
    error = "Fuer das Radar ein Widget mit eingetragener Stations-ID auswaehlen.";
    return false;
  }
  for (int i = 0; i < flat::FAVORITES; ++i) {
    const String key = String("displayFavorite") + (i+1);
    const String labelKey = String("displayLabel") + (i+1);
    if (!request[key].is<const char*>() || !request[labelKey].is<const char*>()) {
      error = "Bitte alle 15 Favoritenfelder uebertragen (leere Felder sind erlaubt).";
      return false;
    }
    String match = request[key].as<String>(), label = request[labelKey].as<String>();
    match.trim();
    label.trim();
    if (label.length() >= sizeof(next.favorites[i].label)) {
      error = "Favorit: maximal 48 Bytes fuer Adresse/Name und 32 Bytes fuer Anzeigename.";
      return false;
    }
    char reason[112];
    if (!flat::normalizeFavorite(match.c_str(), next.favorites[i].match,
                                sizeof(next.favorites[i].match), reason, sizeof(reason))) {
      error = reason;
      return false;
    }
    if (match.isEmpty() && !label.isEmpty()) {
      error = "Ein Anzeigename benoetigt eine Adresse oder einen empfangenen Namen.";
      return false;
    }
    memcpy(next.favorites[i].label, label.c_str(), label.length()+1);
    const String ognKey = String("displayOgn")+(i+1);
    const String ognIdKey = String("displayOgnId")+(i+1);
    if (!request[ognKey].isNull() || !request[ognIdKey].isNull()) {
      if (!request[ognKey].is<bool>() || !request[ognIdKey].is<const char*>()) {
        error = "OGN: Schalter und eindeutiges OGN-Rufzeichen fuer jeden Favoriten uebertragen.";
        return false;
      }
      String callsign = request[ognIdKey].as<String>();
      callsign.trim();
      callsign.toUpperCase();
      next.ogn[i].enabled = request[ognKey].as<bool>();
      if ((!callsign.isEmpty() && !flat::validOgnCallsign(callsign.c_str())) ||
          (next.ogn[i].enabled && (callsign.isEmpty() || match.isEmpty()))) {
        error = "OGN: Favorit und exaktes Rufzeichen angeben, z.B. FNTABC123 oder FLRABC123.";
        return false;
      }
      memcpy(next.ogn[i].callsign, callsign.c_str(), callsign.length()+1);
    }
  }
  if (xSemaphoreTake(panelConfigMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
    error = "Display beschaeftigt. Bitte erneut speichern.";
    return false;
  }
  next.widgets.hiddenPages = panelConfig.widgets.hiddenPages;
  if (!request["displayClouds"].isUnbound()) {
    if (request["displayClouds"].as<bool>()) next.widgets.hiddenPages &= ~flat::HIDE_CLOUDS;
    else next.widgets.hiddenPages |= flat::HIDE_CLOUDS;
  }
  // Group switches. A request without them (an older backup or client)
  // keeps the stored choice; the former switches of the wind rose, the
  // image pages and the advertising picture are accepted and ignored.
  uint8_t groups = storedEnabledGroups;
  for (const auto& entry : kGroupFields) {
    const JsonVariantConst value = request[entry.field];
    if (value.isUnbound()) continue;
    if (!value.is<bool>()) {
      xSemaphoreGive(panelConfigMutex);
      error = "Gruppenschalter muessen an/aus sein.";
      return false;
    }
    if (value.as<bool>()) groups |= entry.group;
    else groups &= ~entry.group;
  }
  Preferences storage;
  const bool opened = storage.begin("flat_display", false);
  // The switches are written with every save: from then on the device
  // counts as set up with them.
  const bool saved = opened && storage.putUChar("enabled", groups) == 1 &&
      storage.putBytes("config", &next, sizeof(next)) == sizeof(next);
  if (opened) storage.end();
  if (saved) {
    storedEnabledGroups = groups;
    panelConfig = next;
    ognConfigure(next.ogn, next.enabled);
    ++panelConfigRevision;
  }
  xSemaphoreGive(panelConfigMutex);
  if (!saved) error = "Displayeinstellungen konnten nicht in NVS gespeichert werden.";
  return saved;
}

void displayTick() {
  static uint32_t lastPublish = 0, sequence = 0;
  static uint32_t lastNoticeState = 0;
  if (!panelQueue || !panelTaskHandle || otaUploadInProgress) return;
  if (xSemaphoreTake(panelPublishMutex, 0) != pdTRUE) return;
  struct PublishGuard {
    ~PublishGuard() { xSemaphoreGive(panelPublishMutex); }
  } guard;
  flat::Snapshot& snapshot = panelMemory->publish;
  flat::TrailHistory& trails = panelMemory->trails;
  const uint32_t now = millis();
  const uint32_t noticeState = ntfyDisplayState();
  if (xSemaphoreTake(panelConfigMutex, 0) != pdTRUE) return;
  const bool changed = publishedRevision != panelConfigRevision;
  const bool buttonChanged = pageButtonQueue && uxQueueMessagesWaiting(pageButtonQueue);
  if (!changed && !buttonChanged && noticeState == lastNoticeState &&
      now - lastPublish < flat::REFRESH_MS) {
    xSemaphoreGive(panelConfigMutex);
    return;
  }
  bool identityChanged = snapshot.config.protocols != panelConfig.protocols;
  for (int i = 0; i < flat::FAVORITES; ++i)
    identityChanged = identityChanged ||
        strcmp(snapshot.config.favorites[i].match, panelConfig.favorites[i].match);
  if (identityChanged) trails.clear();
  snapshot.config = panelConfig;
  publishedRevision = panelConfigRevision;
  xSemaphoreGive(panelConfigMutex);
  lastPublish = now;
  lastNoticeState = noticeState;
  ntfyReadNotice(snapshot.notice);
  snapshot.sequence = sequence++;
  snapshot.elapsedMs = now;
  snapshot.targetCount = snapshot.weatherCount = 0;
  snapshot.status = flat::StationStatus();
  flat::StationStatus& status = snapshot.status;
  settings_lock();
  snapshot.lat = settings.latitude;
  snapshot.lon = settings.longitude;
  snapshot.stationValid = isRequiredSetupComplete() &&
      flat::validPosition(snapshot.lat, snapshot.lon);
  flat::asciiText(snapshot.station, sizeof(snapshot.station), settings.deviceName);
  snprintf(status.wifiSsid, sizeof(status.wifiSsid), "%s", settings.wifi_ssid);
  snprintf(status.apSsid, sizeof(status.apSsid), "%s", settings.ap_ssid);
  snprintf(status.updateBranch, sizeof(status.updateBranch), "%s", settings.updateBranch);
  status.receiveProtocols = (settings.receiveFanet ? 1 : 0) |
      (settings.receiveFlarm ? 2 : 0) | (settings.receiveAdsl ? 4 : 0);
  status.dutyProfile = settings.flarmDutyProfile;
  status.elevation = settings.elevation;
  status.keepAp = settings.keepAP;
  status.apAutoOff = settings.apAutoOff;
  status.batteryPowered = settings.batteryPowered;
  status.solarPowered = settings.solarPowered;
  status.nightSaving = settings.nightSaving;
  status.sleepScheduled = settings.sleepScheduleEnabled;
  status.sleepOffMinutes = settings.sleepOffMinutes;
  status.sleepOnMinutes = settings.sleepOnMinutes;
  status.sendAprs = settings.sendAPRS;
  status.sendBreezedude = settings.sendBreezedude;
  status.autoUpdate = settings.autoUpdate;
  status.diagnostics = !settings.disableDiagnostics;
  status.remoteConfig = !settings.disableRemoteConfig;
  settings_unlock();
  status.wifiConnected = bd_net_sta_connected();
  if (status.wifiConnected) {
    status.wifiRssi = bd_net_sta_rssi();
    snprintf(status.wifiIp, sizeof(status.wifiIp), "%s", bd_net_sta_ip().c_str());
  }
  status.apActive = bd_net_ap_active();
  if (status.apActive)
    snprintf(status.apIp, sizeof(status.apIp), "%s", bd_net_ap_ip().c_str());
  snprintf(status.firmware, sizeof(status.firmware), "%s", fw_version.c_str());
  snprintf(status.ntfy, sizeof(status.ntfy), "%s", ntfyStatus().c_str());
  status.radioAvailable = radio_phy != nullptr;
  status.nightActive = bd_night_active();
  status.batteryVoltage = getBatteryVoltage();
  status.noiseFloor = bd_radio_noise_floor();
  status.noiseAvailable = isfinite(status.noiseFloor);
  status.aprsConnected = aprs.connected();
  BdReceptionSignal signal[3];
  bd_stats_read_signals(signal);
  for (int i = 0; i < 3; ++i) {
    status.signal[i].received = signal[i].received;
    status.signal[i].rssi = signal[i].rssi;
    status.signal[i].snr = signal[i].snr;
    status.signal[i].ageMs = signal[i].ageMs;
  }
  forecastRead(snapshot.forecast, snapshot.lat, snapshot.lon);
  sitesRead(snapshot.sites, snapshot.lat, snapshot.lon, snapshot.stationValid,
            snapshot.forecast);
  const time_t epoch = time(nullptr);
  snapshot.now = epoch;
  struct tm local;
  if (epoch > 1700000000 && localtime_r(&epoch, &local)) {
    strftime(snapshot.updated, sizeof(snapshot.updated), "%H:%M:%S", &local);
  } else {
    snprintf(snapshot.updated, sizeof(snapshot.updated), "+%lus",
             static_cast<unsigned long>(now / 1000));
  }
  store_lock();
  for (int i = 0; i < MAX_DEVICES; ++i) {
    const weatherData& weather = weatherStore[i];
    if (weather.received && now-weather.receivedMs < flat::WEATHER_TTL_MS)
      ++status.weatherStations;
    if (status.nightActive) continue;
    const trackingData& t = trackingStore[i];
    if (flat::targetFresh(t.received, t.receivedMs, now) &&
        flat::validPosition(t.lat, t.lon)) {
      flat::Target& target = snapshot.targets[snapshot.targetCount++];
      target = flat::Target();
      snprintf(target.id, sizeof(target.id), "%02X%04X", t.vid, t.fanet_id);
      flat::asciiText(target.name, sizeof(target.name), t.name.c_str());
      target.protocol = t.srcProto;
      target.aircraft = t.aircraftType;
      target.groundState = t.state;
      target.airborne = t.state == state_Flying;
      target.lat = t.lat;
      target.lon = t.lon;
      target.altitude = t.alt;
      target.speed = t.speed;
      target.climb = t.climb;
      target.heading = t.heading;
      target.ageMs = now - t.receivedMs;
    }
  }
  store_unlock();
  flat::collectReceptionTargets(snapshot);
  if (!status.nightActive) ognRead(snapshot.ogn, nullptr, 0, snapshot.config.ogn);
  flat::collectOgnFavorites(snapshot);
  {
    // Same favourites the OGN pages show: enabled, fresh (max. 3 minutes),
    // not received locally and not a duplicate callsign.
    uint8_t enabled = 0;
    for (const auto& favorite : snapshot.config.ogn)
      enabled += snapshot.config.enabled && favorite.enabled;
    portENTER_CRITICAL(&panelStatusMux);
    ognShownCount = uint8_t(snapshot.ognCount);
    ognEnabledCount = enabled;
    portEXIT_CRITICAL(&panelStatusMux);
  }
  dhvRead(snapshot.dhv);
  flat::mergeDisplayTargets(snapshot);
  {
    // For "Informiere Favoriten": before the target-type filter, so a
    // favourite the radar page hides is still reported.
    static flat::FavoriteSightings sightings;  // guarded by panelPublishMutex
    flat::collectFavoriteSightings(snapshot, uint64_t(esp_timer_get_time())/1000, sightings);
    ntfyFavoriteSightings(sightings);
  }
  flat::filterDisplayTargets(snapshot);
  for (int i = 0; i < snapshot.targetCount; ++i)
    trails.update(snapshot.targets[i], now-snapshot.targets[i].ageMs, now);
  // Queue holds a single immutable latest snapshot; no Strings cross task boundaries.
  xQueueOverwrite(panelQueue, &snapshot);
}
