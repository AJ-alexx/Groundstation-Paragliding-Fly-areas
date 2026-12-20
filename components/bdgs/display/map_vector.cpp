#include "map_vector.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include "widget_svg.h"
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

namespace flat {
namespace {
struct Bytes {
  const uint8_t* data = nullptr;
  size_t size = 0;
  bool is(const char* text) const { return size == strlen(text) && !memcmp(data, text, size); }
};

struct Reader {
  Bytes bytes;
  size_t at = 0;
  bool ok = true;
  uint64_t varint() {
    uint64_t value = 0;
    for (int shift = 0; shift < 64 && at < bytes.size; shift += 7) {
      const auto byte = bytes.data[at++];
      if (shift == 63 && byte > 1) break;
      value |= uint64_t(byte & 127) << shift;
      if (!(byte & 128)) return value;
    }
    ok = false;
    return 0;
  }
  bool field(unsigned& number, unsigned& wire, uint64_t& value, Bytes& body) {
    if (!ok || at == bytes.size) return false;
    const auto tag = varint();
    number = unsigned(tag >> 3);
    wire = unsigned(tag & 7);
    value = 0;
    body = {};
    if (!number || tag > UINT32_MAX) ok = false;
    else if (wire == 0) value = varint();
    else {
      const auto count = wire == 2 ? varint() : wire == 1 ? 8 : wire == 5 ? 4 : UINT64_MAX;
      if (!ok || count > bytes.size-at) ok = false;
      else { body = {bytes.data+at, size_t(count)}; at += size_t(count); }
    }
    return ok;
  }
};

struct Field {
  unsigned number = 0, wire = 0;
  uint64_t value = 0;
  Bytes body;
};
bool next(Reader& reader, Field& f) { return reader.field(f.number, f.wire, f.value, f.body); }
struct Value { Bytes text; uint64_t number = 999; };
constexpr int MAX_VALUES = 4096;
struct Workspace { Value values[MAX_VALUES]; };

bool road(Bytes value) {
  for (const char* name : {"motorway", "trunk", "primary", "secondary", "tertiary", "minor", "service"})
    if (value.is(name)) return true;
  return false;
}

void line(uint8_t* mono, double x0, double y0, double x1, double y1) {
  // Liang-Barsky clips buffered tile coordinates before the bounded raster loop.
  const double dx = x1-x0, dy = y1-y0;
  double lo = 0, hi = 1;
  const double p[] = {-dx, dx, -dy, dy}, q[] = {x0, 255-x0, y0, 255-y0};
  for (int i = 0; i < 4; ++i) {
    if (!p[i]) { if (q[i] < 0) return; }
    else {
      const double t = q[i]/p[i];
      if (p[i] < 0) lo = std::max(lo, t);
      else hi = std::min(hi, t);
    }
  }
  if (lo > hi) return;
  int x = int(std::lround(x0+lo*dx)), y = int(std::lround(y0+lo*dy));
  const int endX = int(std::lround(x0+hi*dx)), endY = int(std::lround(y0+hi*dy));
  const int ax = std::abs(endX-x), ay = -std::abs(endY-y);
  const int sx = x < endX ? 1 : -1, sy = y < endY ? 1 : -1;
  int error = ax+ay;
  for (int count = 0; count <= 512; ++count) {
    if (x >= 0 && x < 256 && y >= 0 && y < 256) mono[y*32+x/8] |= 0x80 >> (x & 7);
    if (x == endX && y == endY) break;
    const int twice = 2*error;
    if (twice >= ay) { error += ay; x += sx; }
    if (twice <= ax) { error += ax; y += sy; }
  }
}

bool geometry(Bytes bytes, unsigned type, unsigned extent, uint8_t* mono, MapPlace* place,
              uint32_t& budget) {
  Reader reader{bytes};
  int64_t x = 0, y = 0;
  bool moved = false;
  while (reader.ok && reader.at < bytes.size) {
    const auto command = reader.varint();
    const unsigned id = command & 7;
    const uint64_t count = command >> 3;
    if (!count || count > 32768 || (id != 1 && id != 2) || (id == 2 && !moved)) return false;
    if (place && (type != 1 || id != 1 || count != 1 || moved)) return false;
    for (uint64_t i = 0; i < count; ++i) {
      if (!budget--) return false;
      const uint64_t a = reader.varint(), b = reader.varint();
      if (!reader.ok || a > UINT32_MAX || b > UINT32_MAX) return false;
      const int64_t nx = x+int64_t(a >> 1)*((a & 1) ? -1 : 1)-int64_t(a & 1);
      const int64_t ny = y+int64_t(b >> 1)*((b & 1) ? -1 : 1)-int64_t(b & 1);
      if (std::abs(nx) > int64_t(extent)*16 || std::abs(ny) > int64_t(extent)*16) return false;
      if (id == 2 && mono) line(mono, x*256.0/extent, y*256.0/extent,
                               nx*256.0/extent, ny*256.0/extent);
      x = nx; y = ny; moved = true;
      if (place) {
        place->x = int16_t(std::lround(x*256.0/extent));
        place->y = int16_t(std::lround(y*256.0/extent));
      }
    }
  }
  return reader.ok && moved;
}

void addPlace(MapPlaces& places, const MapPlace& place) {
  int at = places.count;
  if (at == MAP_TILE_PLACES) {
    at = MAP_TILE_PLACES-1;
    if (place.rank >= places.items[at].rank) return;
  } else ++places.count;
  while (at && places.items[at-1].rank > place.rank) {
    places.items[at] = places.items[at-1];
    --at;
  }
  places.items[at] = place;
}

bool layer(Bytes bytes, Workspace& work, uint8_t* mono, MapPlaces& places, uint32_t& budget) {
  Reader reader{bytes};
  Field f;
  Bytes name;
  unsigned extent = 4096, version = 1;
  int keys = 0, values = 0, classKey = -1, nameKey = -1, rankKey = -1;
  while (next(reader, f)) if (f.number == 1 && f.wire == 2) name = f.body;
  if (!reader.ok) return false;
  const bool roads = name.is("transportation"), towns = name.is("place");
  if (!roads && !towns) return true;
  reader = Reader{bytes};
  while (next(reader, f)) {
    if (f.number == 15 && f.wire == 0) {
      if (f.value != 1 && f.value != 2) return false;
      version = unsigned(f.value);
    } else if (f.number == 5 && f.wire == 0) {
      if (!f.value || f.value > 65536) return false;
      extent = unsigned(f.value);
    } else if (f.number == 3 && f.wire == 2) {
      if (f.body.is("class")) classKey = keys;
      if (f.body.is("name")) nameKey = keys;
      if (f.body.is("rank")) rankKey = keys;
      if (++keys > 512) return false;
    } else if (f.number == 4 && f.wire == 2) {
      if (values == MAX_VALUES) return false;
      auto& v = work.values[values++];
      v = Value();
      Reader value{f.body};
      Field item;
      while (next(value, item)) {
        if (item.number == 1 && item.wire == 2) v.text = item.body;
        if ((item.number == 4 || item.number == 5) && item.wire == 0) v.number = item.value;
        if (item.number == 6 && item.wire == 0 && !(item.value & 1)) v.number = item.value >> 1;
      }
      if (!value.ok) return false;
    }
  }
  if (!reader.ok || (version != 1 && version != 2)) return false;
  reader = Reader{bytes};
  while (next(reader, f)) {
    if (f.number != 2 || f.wire != 2) continue;
    if (!budget--) return false;
    Reader feature{f.body};
    Bytes tags, shape;
    unsigned type = 0;
    Field item;
    while (next(feature, item)) {
      if (item.number == 2 && item.wire == 2) tags = item.body;
      if (item.number == 3 && item.wire == 0) type = unsigned(item.value);
      if (item.number == 4 && item.wire == 2) shape = item.body;
    }
    if (!feature.ok) return false;
    if ((roads && type != 2) || (towns && type != 1)) continue;
    Reader pairs{tags};
    Bytes kind, label;
    uint64_t rank = 999;
    while (pairs.ok && pairs.at < tags.size) {
      const auto key = pairs.varint(), index = pairs.varint();
      if (!pairs.ok || key >= unsigned(keys) || index >= unsigned(values)) return false;
      const auto& v = work.values[index];
      if (int(key) == classKey) kind = v.text;
      if (int(key) == nameKey) label = v.text;
      if (int(key) == rankKey) rank = v.number;
    }
    if (roads && road(kind)) {
      if (!geometry(shape, type, extent, mono, nullptr, budget)) return false;
    } else if (towns && (kind.is("city") || kind.is("town") || kind.is("village")) && label.size) {
      MapPlace place;
      // Do not split long UTF-8 names or turn a truncated name into another place.
      if (label.size >= sizeof(place.name)) continue;
      for (size_t i = 0; i < label.size; ++i)
        if (label.data[i] < 32 || label.data[i] == 127) return false;
      memcpy(place.name, label.data, label.size);
      place.rank = uint16_t((kind.is("city") ? 0 : kind.is("town") ? 1000 : 2000) +
                           std::min(rank, uint64_t(999)));
      if (!geometry(shape, type, extent, nullptr, &place, budget)) return false;
      if (place.x >= 0 && place.x < 256 && place.y >= 0 && place.y < 256) addPlace(places, place);
    }
  }
  return reader.ok;
}
}  // namespace

bool decodeVectorMap(const void* data, size_t length, uint8_t* mono,
                     MapPlaces& places, char* error, size_t errorSize) {
  places.count = 0;
  if (!data || !mono || length > 262144) {
    snprintf(error, errorSize, "Vektorkachel ungueltig / zu gross");
    return false;
  }
  const auto* bytes = static_cast<const uint8_t*>(data);
  uint8_t* expanded = nullptr;
  if (length >= 2 && bytes[0] == 31 && bytes[1] == 139) {
    expanded = inflateMapGzip(data, length, length);
    if (!expanded) {
      snprintf(error, errorSize, "Karten-Gzip ungueltig / PSRAM fehlt");
      return false;
    }
    bytes = expanded;
  }
#ifdef ESP_PLATFORM
  auto* work = static_cast<Workspace*>(
      heap_caps_malloc(sizeof(Workspace), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
  auto* work = static_cast<Workspace*>(malloc(sizeof(Workspace)));
#endif
  if (work) new (work) Workspace;
  memset(mono, 0, 8192);
  Reader tile{{bytes, length}};
  Field f;
  uint32_t budget = 65536;
  bool ok = work != nullptr;
  while (ok && next(tile, f)) {
    if (f.number == 3 && f.wire == 2) ok = layer(f.body, *work, mono, places, budget);
  }
  ok = ok && tile.ok;
#ifdef ESP_PLATFORM
  heap_caps_free(work);
  heap_caps_free(expanded);
#else
  free(work);
  free(expanded);
#endif
  if (!ok) {
    places.count = 0;
    snprintf(error, errorSize, "Vektorkachel ungueltig / Limit / PSRAM");
  }
  return ok;
}
}  // namespace flat
