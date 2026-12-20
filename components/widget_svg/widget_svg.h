#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

namespace flat {

bool prepareWidgetSvg(std::string& svg, char* error, size_t errorSize);
// Cache pixels are even grayscale values, or 1 for solid-black text.
bool renderWidgetSvg(const std::string& svg, uint8_t* gray, int width, int height,
                     char* error, size_t errorSize, bool showHistory = true);
bool widgetFonts(const void* regular, size_t regularSize, const void* bold, size_t boldSize);
bool decodeMapTile(const void* png, size_t length, uint8_t* mono,
                   char* error, size_t errorSize);
// Caller owns the PSRAM result. Compressed input <=256 KiB, output <=512 KiB.
uint8_t* inflateMapGzip(const void* gzip, size_t length, size_t& outputSize);

}
