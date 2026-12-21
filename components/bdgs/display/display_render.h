#pragma once

#include <Adafruit_GFX.h>
#include "display_model.h"

namespace flat {

void renderDisplay(Adafruit_GFX& gfx, const Snapshot& snapshot, const Layout& layout);
// Caption bar along the bottom of a group image: the group's name and
// whether a long button press will open or close it.
constexpr int GROUP_LABEL_TOP = 424;
void renderGroupLabel(Adafruit_GFX& gfx, uint8_t group, bool closed,
                      const char* note = nullptr,
                      const ReceptionHeader* reception = nullptr);
void renderSitesIntroList(Adafruit_GFX& gfx, const SitesView& sites, int64_t now);
// A last value older than three hours is drawn pale: true for the pixels of
// such a value that stay white (every fourth, no two of them touching).
bool renderFadeGap(int x, int y);
uint64_t displayFrameSignature(const uint8_t* pixels, const Snapshot& snapshot);

}  // namespace flat
