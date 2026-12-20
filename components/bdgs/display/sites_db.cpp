#include "sites_model.h"

// Read-only launch-site database in flash, generated from the uploaded DHV
// CSV by tools/generate_sites_db.py. See docs/fluggelaende.md.

namespace flat {
#include "sites_db.inc"
}  // namespace flat
