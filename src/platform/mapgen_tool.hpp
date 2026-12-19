#pragma once
// Command-line map generator (docs/map-generator.md): --generate-map, --mapgen-check, --mapgen-bench.

#include "platform/options.hpp"

#include <string>

namespace d2k::platform {

int runMapgenTool(const Options&, const std::string& dataDir);

}  // namespace d2k::platform
