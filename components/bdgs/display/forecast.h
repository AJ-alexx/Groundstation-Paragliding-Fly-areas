#pragma once
#include "forecast_model.h"
void forecastBegin();
void forecastRead(flat::Forecast& result, double latitude, double longitude);
// "Jetzt aktualisieren": the station forecast and every launch-site forecast
// are due now. False while the weather service has rate-limited the station
// (HTTP 429): then nothing is asked for.
bool forecastRequestRefresh();
// The station forecast of the request has not been started yet.
bool forecastRefreshPending();
bool forecastRefreshSucceeded();
bool forecastSiteRequestInProgress();
// Why the latest launch-site forecast did not load; empty after a success.
void forecastSiteNote(char* output, size_t size);
