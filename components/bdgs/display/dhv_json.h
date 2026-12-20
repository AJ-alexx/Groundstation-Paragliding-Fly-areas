#pragma once
#include "dhv_model.h"
namespace flat {
// Appends one answer in service order. False = nothing of this refresh may be shown.
bool dhvParse(const char* json, size_t length, DhvClub& club, DhvBatch& batch,
              char* error, size_t errorSize, bool general = false);
}
