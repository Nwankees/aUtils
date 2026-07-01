#include "autils/device_enumerator.hpp"

#include "autils/capability_detector.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <regex>
#include <sstream>

#ifdef _WIN32
#define AUTILS_POPEN _popen
#define AUTILS_PCLOSE _pclose
#else
#define AUTILS_POPEN popen
#define AUTILS_PCLOSE pclose
#endif

namespace autils {
namespace {

struct PnpRow {
    std::string name;
    std::string id;
    std::string klass;
};

std::string runCommand(const char* command) {
    std::array<char, 4096> buffer{};
    std::string output;
    FILE* pipe = AUTILS_POPEN(command, "r");
    if (!pipe) {
        return output;
    }
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        output += buffer.data();
    }
    AUTILS_PCLOSE(pipe);
    return output;
}

std::string trim(std::string value) {
    while (!value.empty() && (value.back() == '\r' || value.back() == '\n' || value.back() == ' ')) {
        value.pop_back();
    }
    while (!value.empty() && value.front() == ' ') {
        value.erase(value.begin());
    }
    return value;
}

std::vector<std::string> splitCsvLine(const std::string& line) {
    std::vector<std::string> values;
    std::string current;
    bool quoted = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
                current.push_back('"');
                ++i;
            } else {
                quoted = !quoted;
            }
        } else if (c == ',' && !quoted) {
            values.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    values.push_back(current);
    return values;
}

std::string lowerCopy(std::string value) {
    std::ranges::transform(value, value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

bool looksAndroidRelated(const std::string& text) {
    const std::string value = lowerCopy(text);
    static constexpr std::array needles = {
        "android", "adb", "mtp", "fastboot", "samsung", "pixel", "oneplus",
        "xiaomi", "motorola", "rndis", "midi", "18d1"
    };
    return std::ranges::any_of(needles, [&](const char* needle) {
        return value.find(needle) != std::string::npos;
    });
}

std::vector<PnpRow> parseRows(const std::string& csv) {
    std::vector<PnpRow> rows;
    std::istringstream input(csv);
    std::string line;
    bool header = true;

    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty()) {
            continue;
        }
        if (header) {
            header = false;
            continue;
        }

        const std::vector<std::string> values = splitCsvLine(line);
        if (values.size() < 3) {
            continue;
        }
        PnpRow row{values[0], values[1], values[2]};
        if (looksAndroidRelated(row.name + " " + row.id + " " + row.klass)) {
            rows.push_back(row);
        }
    }

    return rows;
}

void extractVidPid(AndroidDevice& device, const std::string& text) {
    const std::regex pattern("VID_([0-9A-Fa-f]{4}).*PID_([0-9A-Fa-f]{4})");
    std::smatch match;
    if (std::regex_search(text, match, pattern)) {
        device.vendorId = "0x" + match[1].str();
        device.productId = "0x" + match[2].str();
    }
}

AndroidDevice toDevice(const PnpRow& row) {
    AndroidDevice device;
    device.id = row.id.empty() ? row.name : row.id;
    device.name = row.name.empty() ? "Android USB Device" : row.name;
    extractVidPid(device, row.id);

    const std::string text = row.name + " " + row.id + " " + row.klass;
    device.capabilities = CapabilityDetector::detect(text);
    device.interfaces = CapabilityDetector::interfacesFor(device.capabilities);
    return device;
}

} // namespace

std::vector<AndroidDevice> DeviceEnumerator::enumerate() const {
#ifdef _WIN32
    const char* command =
        "powershell -NoProfile -ExecutionPolicy Bypass -Command "
        "\"$ErrorActionPreference='SilentlyContinue'; "
        "Get-PnpDevice -PresentOnly 2>$null | "
        "Select-Object -Property FriendlyName,InstanceId,Class | "
        "ConvertTo-Csv -NoTypeInformation\"";
#else
    const char* command = "printf ''";
#endif

    const std::string output = runCommand(command);
    const std::vector<PnpRow> rows = parseRows(output);
    std::vector<AndroidDevice> devices;
    devices.reserve(rows.size());
    for (const PnpRow& row : rows) {
        devices.push_back(toDevice(row));
    }
    return devices;
}

std::vector<AndroidDevice> DeviceEnumerator::find(const std::string& filter) const {
    std::vector<AndroidDevice> devices = enumerate();
    if (filter.empty()) {
        return devices;
    }

    const std::string needle = lowerCopy(filter);
    std::erase_if(devices, [&](const AndroidDevice& device) {
        const std::string haystack = lowerCopy(device.name + " " + device.id);
        return haystack.find(needle) == std::string::npos;
    });
    return devices;
}

} // namespace autils
