#include "widget_svg.h"

#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

static std::string read(const std::string& path) {
  std::ifstream stream(path, std::ios::binary);
  assert(stream);
  return std::string(std::istreambuf_iterator<char>(stream), {});
}

int main(int argc, char** argv) {
  assert(argc >= 2);
  const std::string fonts = argv[1];
  const auto regular = read(fonts+"/FlatWidgetSans-Regular.ttf");
  const auto bold = read(fonts+"/FlatWidgetSans-Bold.ttf");
  assert(flat::widgetFonts(regular.data(), regular.size(), bold.data(), bold.size()));
  std::vector<uint8_t> pixels(660*336);
  char error[128] = {};
  std::string svg = "<svg width=\"330\" height=\"168\" viewBox=\"0 0 330 168\">"
      "<style>text{fill:var(--ink);font-size:20px}svg{--ink:#16181b;--bg:#fafaf8}</style>"
      "<rect width=\"330\" height=\"168\" fill=\"var(--bg)\"/>"
      "<text x=\"14\" y=\"40\" fill=\"#85888e\">Böen Ø 7,4 km/h</text>"
      "<line x1=\"14\" x2=\"80\" y1=\"90\" y2=\"90\" class=\"grid\"/>"
      "<path d=\"M14 140V90h25V140Z\" fill=\"#34c759\"/></svg>";
  assert(flat::prepareWidgetSvg(svg, error, sizeof(error)));
  assert(svg.find("var(") == std::string::npos);
  assert(flat::renderWidgetSvg(svg, pixels.data(), 660, 336, error, sizeof(error)));
  int ink = 0;
  for (int y = 35; y < 82; ++y)
    for (int x = 25; x < 340; ++x) {
      const auto pixel = pixels[y*660+x];
      ink += pixel < 100;
      assert(pixel >= 240 || pixel == 1);
    }
  assert(ink > 300);  // Text must survive; a geometry-only SVG decoder is insufficient.
  assert((pixels[250*660+50] & 1) == 0 && pixels[250*660+50] < 240);
  std::vector<uint8_t> compact(pixels.size());
  assert(flat::renderWidgetSvg(svg, compact.data(), 660, 336, error, sizeof(error), false));
  assert(compact[250*660+50] >= 240);
  std::string unsafe = "<svg><image href=\"file:///private\"/></svg>";
  assert(!flat::prepareWidgetSvg(unsafe, error, sizeof(error)));
  unsafe = std::string(262145, 'x');
  assert(!flat::prepareWidgetSvg(unsafe, error, sizeof(error)));
  unsafe = "<svg><style>text{fill:var(--missing)}</style></svg>";
  assert(!flat::prepareWidgetSvg(unsafe, error, sizeof(error)));
  unsafe.clear();
  for (int i = 0; i < 65; ++i) unsafe += "<g>";
  for (int i = 0; i < 65; ++i) unsafe += "</g>";
  assert(!flat::prepareWidgetSvg(unsafe, error, sizeof(error)));
  for (int i = 2; i < argc; ++i) {
    std::string original = read(argv[i]);
    assert(flat::prepareWidgetSvg(original, error, sizeof(error)));
    assert(flat::renderWidgetSvg(original, pixels.data(), 660, 336, error, sizeof(error)));
    if (i == 2) {
      int arrowInk = 0;
      for (int y = 104; y < 214; ++y)
        for (int x = 476; x < 586; ++x)
          arrowInk += pixels[y*660+x] < 100;
      assert(arrowInk > 500);
    }
    std::ofstream output(std::string(argv[i])+".pgm", std::ios::binary);
    output << "P5\n660 336\n255\n";
    output.write(reinterpret_cast<const char*>(pixels.data()), pixels.size());
    assert(output);
    assert(flat::renderWidgetSvg(original, compact.data(), 660, 336,
                                 error, sizeof(error), false));
    std::ofstream small(std::string(argv[i])+".compact.pgm", std::ios::binary);
    small << "P5\n660 336\n255\n";
    small.write(reinterpret_cast<const char*>(compact.data()), compact.size());
    assert(small);
  }
}
