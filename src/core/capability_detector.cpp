#include "autils/capability_detector.hpp"

#include <algorithm>
#include <cctype>
#include <set>

namespace autils {
namespace {

std::string lowerCopy(std::string value) {
    std::ranges::transform(value, value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

void addUnique(std::vector<Capability>& values, Capability capability) {
    if (std::ranges::find(values, capability) == values.end()) {
        values.push_back(capability);
    }
}

} // namespace

std::string capabilityName(Capability capability) {
    switch (capability) {
    case Capability::Mtp:
        return "MTP";
    case Capability::Adb:
        return "ADB";
    case Capability::Fastboot:
        return "Fastboot";
    case Capability::Rndis:
        return "RNDIS";
    case Capability::Midi:
        return "MIDI";
    case Capability::AccessoryMode:
        return "Accessory Mode";
    case Capability::Vendor:
        return "Vendor Interface";
    case Capability::Diagnostic:
        return "Diagnostic Interface";
    case Capability::Unknown:
        return "Unknown";
    }
    return "Unknown";
}

std::vector<Capability> CapabilityDetector::detect(const std::string& text) {
    const std::string value = lowerCopy(text);
    std::vector<Capability> capabilities;

    if (contains(value, "mtp") || contains(value, "portable device")) {
        addUnique(capabilities, Capability::Mtp);
    }
    if (contains(value, "adb") || contains(value, "android debug")) {
        addUnique(capabilities, Capability::Adb);
    }
    if (contains(value, "fastboot") || contains(value, "bootloader")) {
        addUnique(capabilities, Capability::Fastboot);
    }
    if (contains(value, "rndis") || contains(value, "cdc") || contains(value, "ncm") ||
        contains(value, "tether") || contains(value, "network")) {
        addUnique(capabilities, Capability::Rndis);
    }
    if (contains(value, "midi")) {
        addUnique(capabilities, Capability::Midi);
    }
    if (contains(value, "accessory") || contains(value, "aoa")) {
        addUnique(capabilities, Capability::AccessoryMode);
    }
    if (contains(value, "diagnostic") || contains(value, "diag")) {
        addUnique(capabilities, Capability::Diagnostic);
    }
    if (contains(value, "vendor") || contains(value, "composite") ||
        contains(value, "vid_") || contains(value, "pid_")) {
        addUnique(capabilities, Capability::Vendor);
    }

    if (capabilities.empty()) {
        capabilities.push_back(Capability::Unknown);
    }

    return capabilities;
}

std::vector<InterfaceInfo> CapabilityDetector::interfacesFor(const std::vector<Capability>& capabilities) {
    std::vector<InterfaceInfo> interfaces;
    int next = 0;
    for (const Capability capability : capabilities) {
        if (capability == Capability::Unknown) {
            continue;
        }
        interfaces.push_back(InterfaceInfo{next++, capabilityName(capability)});
    }

    if (interfaces.empty()) {
        interfaces.push_back(InterfaceInfo{0, "Unknown Interface"});
    }

    return interfaces;
}

} // namespace autils
