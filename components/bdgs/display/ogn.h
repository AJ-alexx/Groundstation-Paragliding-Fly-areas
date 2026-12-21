#pragma once

#include "ogn_model.h"

void ognConfigure(const flat::OgnFavorite* favorites, bool displayEnabled);
void ognRead(flat::OgnPosition* positions, char* status = nullptr, size_t capacity = 0,
             const flat::OgnFavorite* expected = nullptr);
bool ognTick(bool networkReady, bool nightActive = false);
// "Jetzt aktualisieren": a lost connection is tried again now instead of
// after the 60 s pause. An existing connection is left as it is.
void ognRequestReconnect();
