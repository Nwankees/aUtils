#include "autils/capability_detector.hpp"
#include "autils/descriptor_tree.hpp"
#include "autils/device_monitor.hpp"
#include "autils/hash.hpp"
#include "autils/parallel_indexer.hpp"
#include "autils/search_query.hpp"
#include "autils/timer.hpp"
#include "autils/transfer_engine.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

void writeText(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

bool hasCapability(const std::vector<autils::Capability>& values, autils::Capability capability) {
    return std::ranges::find(values, capability) != values.end();
}

void testCapabilityDetection() {
    const auto caps = autils::CapabilityDetector::detect("Google Pixel VID_18D1 PID_4EE7 MTP ADB RNDIS MIDI");
    assert(hasCapability(caps, autils::Capability::Mtp));
    assert(hasCapability(caps, autils::Capability::Adb));
    assert(hasCapability(caps, autils::Capability::Rndis));
    assert(hasCapability(caps, autils::Capability::Midi));
    assert(hasCapability(caps, autils::Capability::Vendor));
}

void testDescriptorTree() {
    autils::AndroidDevice device;
    device.name = "Pixel Test";
    device.vendorId = "0x18D1";
    device.productId = "0x4EE7";
    device.interfaces = {{0, "MTP"}, {1, "ADB"}, {2, "RNDIS"}};

    const std::string tree = autils::UsbDescriptorTree::render(device);
    assert(tree.find("Device Descriptor") != std::string::npos);
    assert(tree.find("Vendor ID: 0x18D1") != std::string::npos);
    assert(tree.find("Interface 1: ADB") != std::string::npos);
}

void testMonitorDiff() {
    autils::AndroidDevice oldDevice;
    oldDevice.id = "old";
    oldDevice.name = "Old Phone";

    autils::AndroidDevice newDevice;
    newDevice.id = "new";
    newDevice.name = "New Phone";

    const auto events = autils::DeviceMonitor::diff({oldDevice}, {newDevice});
    assert(events.size() == 2);
    assert(events[0].type == autils::DeviceEventType::Connected);
    assert(events[1].type == autils::DeviceEventType::Disconnected);
}

void testHash() {
    assert(autils::sha256Text("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

void testIndexSearchAndTransfer() {
    const std::filesystem::path root = std::filesystem::current_path() / "autils_test_fixture";
    std::filesystem::remove_all(root);
    writeText(root / "docs" / "report.pdf", "hello report pdf");
    writeText(root / "docs" / "notes.txt", "small");

    const std::filesystem::path indexPath = root / "index.json";
    const autils::ParallelIndexer indexer(2);
    const autils::IndexResult result = indexer.index(root, indexPath);
    assert(result.stats.filesIndexed == 2);
    assert(result.stats.elapsedSeconds >= 0.0);

    const std::vector<autils::FileRecord> records = autils::ParallelIndexer::load(indexPath);
    assert(records.size() == 2);

    const std::vector<autils::FileRecord> byName = autils::SearchQuery::parse("name:report").filter(records);
    assert(byName.size() == 1);

    const std::vector<autils::FileRecord> byType = autils::SearchQuery::parse("type:pdf size>5").filter(records);
    assert(byType.size() == 1);

    const autils::TransferEngine transfer;
    const autils::TransferResult transferResult =
        transfer.transfer(root / "docs" / "report.pdf", root / "copy.pdf");
    assert(transferResult.verified);
    assert(!std::filesystem::exists(root / "copy.pdf.checkpoint.json"));
    assert(autils::sha256File(root / "docs" / "report.pdf") == autils::sha256File(root / "copy.pdf"));

    std::filesystem::remove_all(root);
}

void testTimer() {
    assert(autils::Timer::formatSeconds(2.135) == "2.13" || autils::Timer::formatSeconds(2.135) == "2.14");
    assert(autils::Timer::throughput(10, 2.0) == 5.0);
}

} // namespace

int main() {
    testCapabilityDetection();
    testDescriptorTree();
    testMonitorDiff();
    testHash();
    testIndexSearchAndTransfer();
    testTimer();
    return 0;
}
