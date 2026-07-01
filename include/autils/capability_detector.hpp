#pragma once

#include "autils/models.hpp"

#include <string>
#include <vector>

namespace autils {

class CapabilityDetector {
public:
    static std::vector<Capability> detect(const std::string& text);
    static std::vector<InterfaceInfo> interfacesFor(const std::vector<Capability>& capabilities);
};

} // namespace autils
