#include "map_vector.h"
#include "esp_heap_caps.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

int allocationLimit = -1, allocationCount = 0;
std::map<void*, size_t> pngAllocations;

int main(int argc, char** argv) {
  assert(argc == 4);
  uint8_t mono[8192];
  flat::MapPlaces places;
  char error[96] = {};
  const auto ink = [&](int x, int y) { return mono[y*32+x/8] & (0x80 >> (x & 7)); };
  for (int fixture = 1; fixture <= 2; ++fixture) {
    std::ifstream input(argv[fixture], std::ios::binary);
    const std::string bytes(std::istreambuf_iterator<char>(input), {});
    allocationLimit = -1;
    allocationCount = 0;
    assert(flat::decodeVectorMap(bytes.data(), bytes.size(), mono, places, error, sizeof(error)));
    assert(ink(0, 128) && ink(128, 128) && ink(255, 128));
    assert(!ink(128, 127) && !ink(128, 129)); // one-pixel roads, not filled polygons
    assert(!ink(128, 64) && !ink(10, 10)); // no footpath, building or POI
    assert(places.count == flat::MAP_TILE_PLACES);
    assert(!strcmp(places.items[0].name, "Gr\xc3\xb6\xc3\x9f" "erstadt"));
    assert(places.items[0].rank < places.items[1].rank);
    assert(places.items[0].x == 128 && places.items[0].y == 128);
    const int allocations = allocationCount;
    assert(pngAllocations.empty());
    for (int fail = 0; fail < allocations; ++fail) {
      allocationLimit = fail;
      allocationCount = 0;
      assert(!flat::decodeVectorMap(bytes.data(), bytes.size(), mono, places, error, sizeof(error)));
      assert(error[0] && places.count == 0 && pngAllocations.empty());
    }
    allocationLimit = -1;
    assert(!flat::decodeVectorMap(bytes.data(), bytes.size()/2, mono, places, error, sizeof(error)));
    assert(pngAllocations.empty());
    if (fixture == 2) {
      auto corrupt = bytes;
      corrupt[corrupt.size()-8] ^= 1;
      assert(!flat::decodeVectorMap(corrupt.data(), corrupt.size(), mono, places, error, sizeof(error)));
      corrupt = bytes;
      corrupt[corrupt.size()-1] = 127; // declared output exceeds the PSRAM limit
      assert(!flat::decodeVectorMap(corrupt.data(), corrupt.size(), mono, places, error, sizeof(error)));
      corrupt = bytes;
      corrupt[corrupt.size()-4] ^= 1; // valid stream but wrong output size
      assert(!flat::decodeVectorMap(corrupt.data(), corrupt.size(), mono, places, error, sizeof(error)));
      assert(pngAllocations.empty());
    }
  }
  std::ifstream input(argv[3], std::ios::binary);
  const std::string malformed(std::istreambuf_iterator<char>(input), {});
  assert(!flat::decodeVectorMap(malformed.data(), malformed.size(), mono, places, error, sizeof(error)));
  const uint8_t invalid[] = {0x1a, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
  assert(!flat::decodeVectorMap(invalid, sizeof(invalid), mono, places, error, sizeof(error)));
  const char empty = 0;
  assert(flat::decodeVectorMap(&empty, 0, mono, places, error, sizeof(error)));
  assert(!places.count && !ink(128, 128) && pngAllocations.empty());
}
