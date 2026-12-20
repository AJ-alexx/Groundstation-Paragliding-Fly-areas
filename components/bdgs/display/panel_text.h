#pragma once

#include <stddef.h>

namespace flat {
enum class PanelEncoding { Fixed, Latin1 };
size_t panelText(char* output, size_t capacity, const char* utf8, PanelEncoding encoding);
}
