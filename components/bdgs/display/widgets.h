#pragma once

#include "display_model.h"

void widgetsBegin();
bool widgetsLock(flat::Snapshot& snapshot);
void widgetsUnlock();
bool displayWidgetSettings(flat::WidgetSettings& config, bool& enabled);
// "Jetzt aktualisieren": every configured widget is due now.
void widgetsRequestRefresh();
bool widgetsRefreshPending();
bool widgetsRefreshSucceeded(const flat::WidgetSettings& settings);
