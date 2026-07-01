#pragma once

#include "autils/models.hpp"

#include <string>

namespace autils {

class UsbDescriptorTree {
public:
    static std::string render(const AndroidDevice& device);
};

} // namespace autils
