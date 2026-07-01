#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace autils {

enum class Capability {
    Mtp,
    Adb,
    Fastboot,
    Rndis,
    Midi,
    AccessoryMode,
    Vendor,
    Diagnostic,
    Unknown
};

struct InterfaceInfo {
    int number = 0;
    std::string name;
};

struct AndroidDevice {
    std::string id;
    std::string name;
    std::string vendorId;
    std::string productId;
    std::vector<Capability> capabilities;
    std::vector<InterfaceInfo> interfaces;
};

struct FileRecord {
    std::filesystem::path path;
    std::uintmax_t size = 0;
    std::int64_t modified = 0;
    std::string hash;
    std::string mimeType;
    std::string deviceId = "local";
};

std::string capabilityName(Capability capability);

} // namespace autils
