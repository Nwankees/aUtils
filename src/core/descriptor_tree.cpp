#include "autils/descriptor_tree.hpp"

#include "autils/capability_detector.hpp"

#include <sstream>

namespace autils {

std::string UsbDescriptorTree::render(const AndroidDevice& device) {
    std::ostringstream out;
    out << "Device Descriptor\n";
    out << "|-- Name: " << (device.name.empty() ? "Unknown Android Device" : device.name) << "\n";
    out << "|-- Vendor ID: " << (device.vendorId.empty() ? "Unknown" : device.vendorId) << "\n";
    out << "|-- Product ID: " << (device.productId.empty() ? "Unknown" : device.productId) << "\n";
    out << "`-- Configurations\n";

    const std::vector<InterfaceInfo> interfaces =
        device.interfaces.empty() ? CapabilityDetector::interfacesFor(device.capabilities) : device.interfaces;

    for (std::size_t i = 0; i < interfaces.size(); ++i) {
        const bool last = i + 1 == interfaces.size();
        out << "    " << (last ? "`-- " : "|-- ");
        out << "Interface " << interfaces[i].number << ": " << interfaces[i].name << "\n";
    }

    return out.str();
}

} // namespace autils
