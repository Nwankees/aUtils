#include "autils/device_monitor.hpp"

#include <map>

namespace autils {

std::vector<DeviceEvent> DeviceMonitor::diff(const std::vector<AndroidDevice>& before,
                                             const std::vector<AndroidDevice>& after) {
    std::map<std::string, AndroidDevice> oldDevices;
    std::map<std::string, AndroidDevice> newDevices;

    for (const AndroidDevice& device : before) {
        oldDevices[device.id] = device;
    }
    for (const AndroidDevice& device : after) {
        newDevices[device.id] = device;
    }

    std::vector<DeviceEvent> events;
    for (const auto& [id, device] : newDevices) {
        if (!oldDevices.contains(id)) {
            events.push_back(DeviceEvent{DeviceEventType::Connected, device});
        }
    }
    for (const auto& [id, device] : oldDevices) {
        if (!newDevices.contains(id)) {
            events.push_back(DeviceEvent{DeviceEventType::Disconnected, device});
        }
    }

    return events;
}

std::string eventTypeName(DeviceEventType type) {
    return type == DeviceEventType::Connected ? "Device Connected" : "Device Disconnected";
}

} // namespace autils
