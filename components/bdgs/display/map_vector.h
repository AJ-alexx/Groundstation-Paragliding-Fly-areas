#pragma once

#include <stddef.h>
#include <stdint.h>

namespace flat {

constexpr int MAP_TILE_PLACES = 8, MAP_VIEW_PLACES = 4;
struct MapPlace {
  int16_t x = 0, y = 0;
  uint16_t rank = 0;
  char name[48] = {};
};
struct MapPlaces {
  MapPlace items[MAP_TILE_PLACES];
  uint8_t count = 0;
};

// OpenMapTiles transportation lines and settlement points only; no full renderer.
bool decodeVectorMap(const void* data, size_t length, uint8_t* mono,
                     MapPlaces& places, char* error, size_t errorSize);

}  // namespace flat
