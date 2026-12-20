#pragma once

#include <algorithm>
#include <cmath>
#include <stdint.h>
#include "map_vector.h"

namespace flat {

constexpr int MAP_WIDTH = 352, MAP_HEIGHT = 352, MAP_STRIDE = MAP_WIDTH/8;
constexpr double MAP_LAT_LIMIT = 85.0511287798066;
constexpr double MAP_CIRCUMFERENCE = 40075016.68557849;
struct MapPoint { double x, y; };
struct MapView {
  int zoom = 0;
  double left = 0, top = 0, step = 1;
  bool valid = false;
};
struct MapImage {
  const uint8_t* pixels = nullptr;
  const MapPlaces* places = nullptr;
  MapView view;
  char error[96] = {};
};

inline bool mapPosition(double lat, double lon) {
  return std::isfinite(lat) && std::isfinite(lon) &&
      std::abs(lat) <= MAP_LAT_LIMIT && std::abs(lon) <= 180;
}

inline MapPoint mapWorld(double lat, double lon, int zoom) {
  const double size = double(256U << zoom);
  return {(lon+180)/360*size,
          (1-std::asinh(std::tan(lat*3.14159265358979323846/180))/
           3.14159265358979323846)/2*size};
}

inline MapPoint mapPixel(const MapView& view, double lat, double lon) {
  auto point = mapWorld(lat, lon, view.zoom);
  const double size = double(256U << view.zoom);
  double dx = point.x-(view.left+MAP_WIDTH*view.step/2);
  dx -= std::floor(dx/size+0.5)*size;
  return {MAP_WIDTH/2.0+dx/view.step, (point.y-view.top)/view.step};
}

inline bool sameMap(const MapView& a, const MapView& b) {
  return a.valid == b.valid && a.zoom == b.zoom &&
      a.left == b.left && a.top == b.top && a.step == b.step;
}

inline MapView favoriteMap(double lat, double lon) {
  MapView view;
  if (!mapPosition(lat, lon)) return view;
  // Quantising the scale avoids changing the request for every APRS packet.
  const double scaleLat = std::round(lat*10)/10;
  const double equator = MAP_CIRCUMFERENCE*
      std::cos(scaleLat*3.14159265358979323846/180)/256;
  const double resolution = 10000.0/MAP_WIDTH;
  view.zoom = std::max(0, std::min(17, int(std::floor(std::log2(equator/resolution)))));
  view.step = resolution/(equator/(1U << view.zoom));
  const auto point = mapWorld(lat, lon, view.zoom);
  const double grid = 32*view.step;
  view.left = std::floor(point.x/grid)*grid-MAP_WIDTH*view.step/2;
  view.top = std::floor(point.y/grid)*grid-MAP_HEIGHT*view.step/2;
  view.valid = true;
  return view;
}

inline bool mapContains(const MapView& view, double lat, double lon, int margin = 0) {
  if (!view.valid || !mapPosition(lat, lon)) return false;
  const auto p = mapPixel(view, lat, lon);
  return p.x >= margin && p.y >= margin &&
      p.x < MAP_WIDTH-margin && p.y < MAP_HEIGHT-margin;
}

}  // namespace flat
