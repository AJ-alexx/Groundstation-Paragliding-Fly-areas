#pragma once

#include "display_model.h"

void mapsBegin();
void mapsRequest(const flat::Snapshot& snapshot);
// Called only by the existing widget worker: at most one HTTPS tile per pass.
void mapsTick();
bool mapsLock(flat::Snapshot& snapshot);
void mapsUnlock();
