#include "widget_svg.h"

#include <lunasvg.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace flat {

bool prepareWidgetSvg(std::string& svg, char* error, size_t errorSize) {
  const auto fail = [&](const char* reason) {
    snprintf(error, errorSize, "%s", reason);
    return false;
  };
  if (svg.size() > 262144) return fail("Widget-SVG ist zu gross");
  size_t position = 0;
  int depth = 0, nodes = 0;
  while ((position = svg.find('<', position)) != std::string::npos) {
    const size_t start = ++position;
    const bool closing = svg[position] == '/';
    const size_t nameStart = start + (closing ? 1 : 0);
    const size_t nameEnd = svg.find_first_of(" \t\r\n/>", nameStart);
    const size_t end = svg.find('>', nameEnd);
    if (nameEnd == std::string::npos || end == std::string::npos)
      return fail("Unvollstaendiges Widget-SVG");
    const std::string name = svg.substr(nameStart, nameEnd-nameStart);
    const char* allowed[] = {"svg", "title", "desc", "style", "rect", "circle", "ellipse",
        "line", "path", "polygon", "polyline", "text", "tspan", "a", "g",
        "defs", "clipPath", "linearGradient", "radialGradient", "stop"};
    bool known = false;
    for (const char* tag : allowed) known = known || name == tag;
    if (!known) return fail("Nicht unterstuetztes SVG-Element im Widget");
    if (++nodes > 4096) return fail("Widget-SVG enthaelt zu viele Elemente");
    if (closing) --depth;
    else if (svg[end-1] != '/') ++depth;
    if (depth < 0 || depth > 64) return fail("Ungueltige SVG-Verschachtelung");
    position = end+1;
  }
  if (!nodes || depth) return fail("Ungueltiges Widget-SVG");
  const size_t styleStart = svg.find("<style>");
  const size_t styleEnd = svg.find("</style>", styleStart);
  if (styleStart == std::string::npos || styleEnd == std::string::npos)
    return fail("Widget-Format geaendert: Styles fehlen");
  const std::string css = svg.substr(styleStart+7, styleEnd-styleStart-7);
  // LunaSVG does not resolve CSS custom properties; use the server's own palette.
  position = 0;
  while ((position = css.find("--", position)) != std::string::npos) {
    const size_t colon = css.find(':', position);
    const size_t delimiter = css.find_first_of(";}", position);
    if (colon == std::string::npos || delimiter == std::string::npos) break;
    if (colon > delimiter || css.substr(position, colon-position).find_first_of(");{") !=
        std::string::npos) { position += 2; continue; }
    const std::string key = "var("+css.substr(position, colon-position)+")";
    const std::string value = css.substr(colon+1, delimiter-colon-1);
    size_t match = 0;
    while ((match = svg.find(key, match)) != std::string::npos) {
      svg.replace(match, key.size(), value);
      match += value.size();
    }
    position = delimiter+1;
  }
  if (svg.find("var(") != std::string::npos)
    return fail("Widget-Format geaendert: unbekannte CSS-Variable");
  return true;
}

bool widgetFonts(const void* regular, size_t regularSize, const void* bold, size_t boldSize) {
  return lunasvg_add_font_face_from_data("", false, false, regular, regularSize, nullptr, nullptr) &&
      lunasvg_add_font_face_from_data("", true, false, bold, boldSize, nullptr, nullptr);
}

bool renderWidgetSvg(const std::string& svg, uint8_t* gray, int width, int height,
                     char* error, size_t errorSize, bool showHistory) {
  auto document = lunasvg::Document::loadFromData(svg);
  if (!document || document->width() != 330 || document->height() != 168) {
    snprintf(error, errorSize, "Widget-SVG ist ungueltig oder hat ein neues Format");
    return false;
  }
  if (!showHistory) {
    bool history = false;
    for (const auto& node : document->documentElement().children()) {
      auto element = node.toElement();
      if (!element) continue;
      history = history || element.getAttribute("class") == "grid";
      if (history) element.setAttribute("display", "none");
    }
    if (!history && !document->querySelectorAll(".gh,.axis").empty()) {
      snprintf(error, errorSize, "Widget-Format geaendert: Verlauf nicht abtrennbar");
      return false;
    }
    document->documentElement().setAttribute("viewBox", "0 0 330 100");
  }
  document->applyStyleSheet(
      "svg text,svg tspan{visibility:hidden}"
      "svg .bg{fill:#fff;stroke:none}"
      "svg path,svg polygon{stroke:#000;stroke-width:0.7;stroke-linejoin:round}"
      "svg .gh{opacity:1;fill-opacity:0.32}");
  {
    auto bitmap = document->renderToBitmap(width, height, 0xffffffff);
    if (bitmap.isNull()) {
      snprintf(error, errorSize, "Nicht genug Speicher fuer Widget-Grafik");
      return false;
    }
    for (int y = 0; y < height; ++y) {
      const auto* row = bitmap.data()+y*bitmap.stride();
      for (int x = 0; x < width; ++x) {
        uint32_t pixel;
        memcpy(&pixel, row+4*x, sizeof(pixel));
        gray[y*width+x] = ((77*((pixel>>16)&255)+150*((pixel>>8)&255)+29*(pixel&255))>>8) & 254;
      }
    }
  }
  // Keep lettering separate from halftoned fills, including after downscaling.
  document->applyStyleSheet(
      "svg *{visibility:hidden}"
      "svg text,svg tspan{visibility:visible;fill:#000;fill-opacity:1;opacity:1;stroke:none}"
      "svg .tip text,svg .tip tspan{visibility:hidden}");
  auto bitmap = document->renderToBitmap(width, height, 0x00000000);
  if (bitmap.isNull()) {
    snprintf(error, errorSize, "Nicht genug Speicher fuer Widget-Grafik");
    return false;
  }
  for (int y = 0; y < height; ++y) {
    const auto* row = bitmap.data()+y*bitmap.stride();
    for (int x = 0; x < width; ++x) {
      uint32_t pixel;
      memcpy(&pixel, row+4*x, sizeof(pixel));
      if ((pixel>>24) >= 128) gray[y*width+x] = 1;
    }
  }
  return true;
}

}  // namespace flat
