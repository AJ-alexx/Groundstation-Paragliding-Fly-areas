#pragma once

#include "types.h"

// Producers only copy bounded telemetry; all APRS socket work runs in net.
void bd_aprs_tracking(const trackingData& data, bool ground = false);
void bd_aprs_weather(const weatherData& data);
void bd_aprs_name(const String& id, const char* name, float snr);
void bd_aprs_drain(bool networkReady);
uint32_t bd_aprs_dropped();
