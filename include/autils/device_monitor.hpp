#pragma once

#include "autils/models.hpp"

#include <string>
#include <vector>

namespace autils {

enum class DeviceEventType {
    Connected,
    Disconnected
};

struct DeviceEvent {
    DeviceEventType type;
    AndroidDevice device;
};

class DeviceMonitor {
public:
    static std::vector<DeviceEvent> diff(const std::vector<AndroidDevice>& before,
                                         const std::vector<AndroidDevice>& after);
};

std::string eventTypeName(DeviceEventType type);

} // namespace autils
