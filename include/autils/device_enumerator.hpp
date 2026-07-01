#pragma once

#include "autils/models.hpp"

#include <string>
#include <vector>

namespace autils {

class DeviceEnumerator {
public:
    std::vector<AndroidDevice> enumerate() const;
    std::vector<AndroidDevice> find(const std::string& filter) const;
};

} // namespace autils
