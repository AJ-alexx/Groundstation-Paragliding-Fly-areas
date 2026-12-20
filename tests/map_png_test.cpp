#include "widget_svg.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include "esp_heap_caps.h"

int allocationLimit = -1, allocationCount = 0;
std::map<void*, size_t> pngAllocations;

int main(int argc, char** argv) {
  assert(argc == 4);
  std::ifstream input(argv[1], std::ios::binary);
  std::string png(std::istreambuf_iterator<char>(input), {});
  uint8_t mono[8192];
  char error[96] = {};
  assert(flat::decodeMapTile(png.data(), png.size(), mono, error, sizeof(error)));
  const auto ink = [&](int x, int y) { return mono[y*32+x/8] & (0x80 >> (x & 7)); };
  assert(ink(50, 75) && ink(75, 75) && ink(99, 75));
  assert(!ink(49, 75) && !ink(0, 0) && !ink(250, 250));
  assert(pngAllocations.empty());
  for (int fixture = 1; fixture < argc; ++fixture) {
    std::ifstream image(argv[fixture], std::ios::binary);
    const std::string data(std::istreambuf_iterator<char>(image), {});
    allocationLimit = -1;
    allocationCount = 0;
    assert(flat::decodeMapTile(data.data(), data.size(), mono, error, sizeof(error)));
    if (fixture > 1) assert(ink(75, 75));
    const int allocations = allocationCount;
    assert(pngAllocations.empty());
    for (int fail = 0; fail < allocations; ++fail) {
      allocationLimit = fail;
      allocationCount = 0;
      assert(!flat::decodeMapTile(data.data(), data.size(), mono, error, sizeof(error)));
      assert(error[0] && pngAllocations.empty());
    }
  }
  allocationLimit = -1;
  assert(!flat::decodeMapTile(png.data(), 30, mono, error, sizeof(error)));
  assert(!flat::decodeMapTile(png.data(), png.size()/2, mono, error, sizeof(error)));
  png[18] = 2;
  assert(!flat::decodeMapTile(png.data(), png.size(), mono, error, sizeof(error)));
  assert(!flat::decodeMapTile(nullptr, 100, mono, error, sizeof(error)));
}
