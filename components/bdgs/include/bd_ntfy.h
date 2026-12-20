#pragma once

#include <ArduinoJson.h>
#include <WString.h>
#include "ntfy_model.h"
#include "favorite_watch.h"
#include "ntfy_service.h"

void ntfyBegin(bool resetSettings);
void ntfyReadSettings(JsonDocument& response, bool includeSecret = false);
bool ntfySaveSettings(JsonVariantConst request, String& error);
uint32_t ntfyDisplayState();
void ntfyReadNotice(flat::Notice& output);
String ntfyStatus();
// Latest favourite sightings from the display publisher, for the ntfy
// commands "Informiere Favoriten" / "Favoriten stopp". Never blocks.
void ntfyFavoriteSightings(const flat::FavoriteSightings& sightings);
