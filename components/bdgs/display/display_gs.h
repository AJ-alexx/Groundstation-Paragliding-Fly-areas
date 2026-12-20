#pragma once

#include <ArduinoJson.h>

void displayBegin(bool resetSettings);
void displayButtonStart(void* task);
bool displayButtonPoll();
bool displayIsEnabled();
bool displayTrackingActive();
void displaySitesChanged();
void displayTick();
void displayReadSettings(JsonDocument& response);
void displayReadStatus(JsonDocument& response);
bool displaySaveSettings(JsonVariantConst request, String& error);
