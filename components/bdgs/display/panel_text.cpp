#include "panel_text.h"

#include <stdint.h>

namespace flat {
namespace {
uint32_t nextCharacter(const unsigned char*& text) {
  const unsigned char lead = *text++;
  if (lead < 128) return lead;
  const int count = lead >= 0xF0 && lead <= 0xF4 ? 3 :
      lead >= 0xE0 && lead <= 0xEF ? 2 : lead >= 0xC2 && lead <= 0xDF ? 1 : 0;
  if (!count) return 0xFFFD;
  uint32_t value = lead & (0x7F >> count);
  for (int i = 0; i < count; ++i) {
    if ((*text & 0xC0) != 0x80) return 0xFFFD;
    value = (value << 6) | (*text++ & 0x3F);
  }
  if ((count == 2 && value < 0x800) || (count == 3 && value < 0x10000) ||
      value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return 0xFFFD;
  return value;
}

unsigned char encoded(uint32_t value, PanelEncoding encoding) {
  if (value < 128) return value >= 32 || value == '\n' ? value : '?';
  const uint32_t punctuation[] = {0x2013,0x2014,0x2018,0x2019,0x201C,0x201D,0x2022,0x2026};
  for (unsigned i = 0; i < 8; ++i)
    if (value == punctuation[i])
      return encoding == PanelEncoding::Latin1 ? 128+i :
          i < 2 ? '-' : i < 4 ? '\'' : i < 6 ? '"' : i == 6 ? '*' : '.';
  if (encoding == PanelEncoding::Latin1) return value >= 160 && value <= 255 ? value : '?';
  const uint16_t accents[] = {
      0xC7,0xFC,0xE9,0xE2,0xE4,0xE0,0xE5,0xE7,0xEA,0xEB,0xE8,0xEF,0xEE,0xEC,0xC4,0xC5,
      0xC9,0xE6,0xC6,0xF4,0xF6,0xF2,0xFB,0xF9,0xFF,0xD6,0xDC,0xA2,0xA3,0xA5};
  for (unsigned i = 0; i < sizeof(accents)/sizeof(accents[0]); ++i)
    if (value == accents[i]) return 128+i;
  switch (value) {
    case 0xE1: return 160; case 0xED: return 161; case 0xF3: return 162; case 0xFA: return 163;
    case 0xF1: return 164; case 0xD1: return 165; case 0xAA: return 166; case 0xBA: return 167;
    case 0xBF: return 168; case 0xAC: return 170; case 0xBD: return 171; case 0xBC: return 172;
    case 0xA1: return 173; case 0xAB: return 174; case 0xBB: return 175;
    case 0xDF: return 225; case 0xB5: return 230; case 0xB1: return 241; case 0xF7: return 246;
    case 0xB0: return 248; case 0xB7: return 250; case 0xB2: return 253; case 0xA0: return ' ';
    default: return '?';
  }
}
}

size_t panelText(char* output, size_t capacity, const char* utf8, PanelEncoding encoding) {
  if (!capacity) return 0;
  const unsigned char* text = reinterpret_cast<const unsigned char*>(utf8);
  size_t used = 0;
  while (*text && used+1 < capacity) output[used++] = encoded(nextCharacter(text), encoding);
  output[used] = '\0';
  return used;
}
}
