#include "autils/capability_detector.hpp"
#include "autils/descriptor_tree.hpp"
#include "autils/device_enumerator.hpp"
#include "autils/device_monitor.hpp"
#include "autils/parallel_indexer.hpp"
#include "autils/search_query.hpp"
#include "autils/timer.hpp"
#include "autils/transfer_engine.hpp"

#include <chrono>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <conio.h>
#endif

namespace {

void printUsage() {
    std::cout
        << "aUtils - Android USB utilities for Windows\n\n"
        << "Usage:\n"
        << "  autils devices\n"
        << "  autils inspect [filter]\n"
        << "  autils monitor\n"
        << "  autils index <path>\n"
        << "  autils search <query>\n"
        << "  autils transfer <src> <dst>\n";
}

void printInteractiveMenu() {
    std::cout
        << "\n"
        << "aUtils Menu\n"
        << "1. List devices\n"
        << "2. Inspect devices\n"
        << "3. Monitor device events\n"
        << "4. Index files\n"
        << "5. Search index\n"
        << "6. Transfer file\n"
        << "7. Show command help\n"
        << "q. Quit\n\n"
        << "Choose an option, or type a command like: devices, inspect, index .., search name:README\n"
        << "> ";
}

std::string joinCapabilities(const std::vector<autils::Capability>& capabilities) {
    std::ostringstream out;
    for (std::size_t i = 0; i < capabilities.size(); ++i) {
        if (i != 0) {
            out << ", ";
        }
        out << autils::capabilityName(capabilities[i]);
    }
    return out.str();
}

std::string nowTime() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    std::ostringstream out;
    out << std::put_time(&local, "%H:%M:%S");
    return out.str();
}

int devicesCommand() {
    const autils::DeviceEnumerator enumerator;
    const std::vector<autils::AndroidDevice> devices = enumerator.enumerate();
    if (devices.empty()) {
        std::cout << "No Android USB devices found.\n";
        return 0;
    }

    for (const autils::AndroidDevice& device : devices) {
        std::cout << device.name << "\n";
        std::cout << "  ID: " << device.id << "\n";
        if (!device.vendorId.empty() || !device.productId.empty()) {
            std::cout << "  USB: " << (device.vendorId.empty() ? "Unknown" : device.vendorId)
                      << ":" << (device.productId.empty() ? "Unknown" : device.productId) << "\n";
        }
        std::cout << "  Capabilities: " << joinCapabilities(device.capabilities) << "\n\n";
    }
    return 0;
}

int inspectCommand(int argc, char** argv) {
    const std::string filter = argc >= 3 ? argv[2] : "";
    const autils::DeviceEnumerator enumerator;
    const std::vector<autils::AndroidDevice> devices = enumerator.find(filter);
    if (devices.empty()) {
        std::cout << "No matching Android USB devices found.\n";
        return 0;
    }

    for (const autils::AndroidDevice& device : devices) {
        std::cout << autils::UsbDescriptorTree::render(device) << "\n";
        std::cout << "Capabilities: " << joinCapabilities(device.capabilities) << "\n\n";
    }
    return 0;
}

int monitorCommand() {
    const autils::DeviceEnumerator enumerator;
    std::vector<autils::AndroidDevice> previous = enumerator.enumerate();
    std::cout << "Monitoring Android USB devices.";
#ifdef _WIN32
    std::cout << " Press q to return to the menu.\n";
#else
    std::cout << " Press Ctrl+C to stop.\n";
#endif

    int ticks = 0;
    for (;;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
#ifdef _WIN32
        if (_kbhit()) {
            const int key = _getch();
            if (key == 'q' || key == 'Q' || key == 27) {
                std::cout << "Stopped monitoring.\n";
                return 0;
            }
        }
#endif

        ++ticks;
        if (ticks < 8) {
            continue;
        }
        ticks = 0;

        std::vector<autils::AndroidDevice> current = enumerator.enumerate();
        const std::vector<autils::DeviceEvent> events = autils::DeviceMonitor::diff(previous, current);
        for (const autils::DeviceEvent& event : events) {
            std::cout << "[" << nowTime() << "] " << autils::eventTypeName(event.type) << ":\n";
            std::cout << event.device.name << "\n\n";
        }
        previous = std::move(current);
    }
}

int indexCommand(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "index requires a path.\n";
        return 2;
    }

    const autils::ParallelIndexer indexer;
    const autils::IndexResult result = indexer.index(argv[2]);
    std::cout << "Indexed " << result.stats.filesIndexed << " files\n";
    std::cout << "Elapsed: " << autils::Timer::formatSeconds(result.stats.elapsedSeconds) << " seconds\n";
    std::cout << "Throughput: " << static_cast<std::uintmax_t>(result.stats.filesPerSecond) << " files/sec\n";
    std::cout << "Index: " << autils::ParallelIndexer::defaultIndexPath().string() << "\n";
    return 0;
}

int searchCommand(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "search requires a query.\n";
        return 2;
    }

    std::ostringstream queryText;
    for (int i = 2; i < argc; ++i) {
        if (i != 2) {
            queryText << ' ';
        }
        queryText << argv[i];
    }

    const std::vector<autils::FileRecord> records = autils::ParallelIndexer::load();
    const std::vector<autils::FileRecord> matches = autils::SearchQuery::parse(queryText.str()).filter(records);
    std::cout << "Found " << matches.size() << " files\n";
    for (const autils::FileRecord& record : matches) {
        std::cout << record.path.string() << "  " << record.size << " bytes  " << record.mimeType << "\n";
    }
    return 0;
}

int transferCommand(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "transfer requires <src> and <dst>.\n";
        return 2;
    }

    std::uintmax_t lastPercent = 101;
    const autils::TransferEngine engine;
    const autils::TransferResult result = engine.transfer(argv[2], argv[3], [&](std::uintmax_t copied, std::uintmax_t total) {
        const std::uintmax_t percent = total == 0 ? 100 : (copied * 100) / total;
        if (percent != lastPercent && (percent % 10 == 0 || percent == 100)) {
            std::cout << "Progress: " << percent << "%\n";
            lastPercent = percent;
        }
    });

    std::cout << "Transferred " << result.bytesTransferred << " bytes\n";
    std::cout << "Elapsed: " << autils::Timer::formatSeconds(result.elapsedSeconds) << " seconds\n";
    std::cout << "Resumed: " << (result.resumed ? "yes" : "no") << "\n";
    std::cout << "Verified: " << (result.verified ? "yes" : "no") << "\n";
    return result.verified ? 0 : 1;
}

std::vector<std::string> splitCommandLine(const std::string& input) {
    std::vector<std::string> parts;
    std::string current;
    bool quoted = false;

    for (const char c : input) {
        if (c == '"') {
            quoted = !quoted;
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(c)) && !quoted) {
            if (!current.empty()) {
                parts.push_back(current);
                current.clear();
            }
            continue;
        }
        current.push_back(c);
    }

    if (!current.empty()) {
        parts.push_back(current);
    }
    return parts;
}

int runCommand(const std::vector<std::string>& args) {
    std::vector<char*> argv;
    argv.reserve(args.size());
    for (const std::string& arg : args) {
        argv.push_back(const_cast<char*>(arg.c_str()));
    }

    const int argc = static_cast<int>(argv.size());
    if (argc < 2) {
        printUsage();
        return 0;
    }

    const std::string command = argv[1];
    if (command == "devices") {
        return devicesCommand();
    }
    if (command == "inspect") {
        return inspectCommand(argc, argv.data());
    }
    if (command == "monitor") {
        return monitorCommand();
    }
    if (command == "index") {
        return indexCommand(argc, argv.data());
    }
    if (command == "search") {
        return searchCommand(argc, argv.data());
    }
    if (command == "transfer") {
        return transferCommand(argc, argv.data());
    }

    printUsage();
    return 2;
}

std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string value;
    std::getline(std::cin, value);
    return value;
}

int interactiveMenu() {
    std::cout << "aUtils interactive mode. Run commands without restarting the program.\n";

    for (;;) {
        printInteractiveMenu();
        std::string choice;
        std::getline(std::cin, choice);

        if (choice == "q" || choice == "quit" || choice == "exit") {
            std::cout << "Goodbye.\n";
            return 0;
        }

        try {
            if (choice == "1") {
                devicesCommand();
            } else if (choice == "2") {
                const std::string filter = ask("Filter, or press Enter for all devices: ");
                runCommand(filter.empty() ? std::vector<std::string>{"autils", "inspect"}
                                          : std::vector<std::string>{"autils", "inspect", filter});
            } else if (choice == "3") {
                std::cout << "Monitoring runs until you press Ctrl+C.\n";
                monitorCommand();
            } else if (choice == "4") {
                const std::string path = ask("Folder or file to index (must be a normal Windows path, not an MTP phone shortcut): ");
                if (!path.empty()) {
                    runCommand({"autils", "index", path});
                }
            } else if (choice == "5") {
                const std::string query = ask("Search query, for example name:README or type:pdf: ");
                if (!query.empty()) {
                    runCommand({"autils", "search", query});
                }
            } else if (choice == "6") {
                std::string source = ask("Source file, or paste: <source> <destination>: ");
                std::string destination = ask("Destination file or folder: ");
                if (destination.empty()) {
                    std::vector<std::string> parts = splitCommandLine(source);
                    if (parts.size() == 2) {
                        source = parts[0];
                        destination = parts[1];
                    }
                }
                if (!source.empty() && !destination.empty()) {
                    runCommand({"autils", "transfer", source, destination});
                } else {
                    std::cout << "Transfer cancelled. Provide both source and destination.\n";
                }
            } else if (choice == "7" || choice == "help") {
                printUsage();
            } else if (!choice.empty()) {
                std::vector<std::string> command = splitCommandLine(choice);
                command.insert(command.begin(), "autils");
                runCommand(command);
            }
        } catch (const std::exception& ex) {
            std::cerr << "error: " << ex.what() << "\n";
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            return interactiveMenu();
        }

        std::vector<std::string> args;
        args.reserve(static_cast<std::size_t>(argc));
        for (int i = 0; i < argc; ++i) {
            args.emplace_back(argv[i]);
        }
        return runCommand(args);
    } catch (const std::exception& ex) {
        std::cerr << "error: " << ex.what() << "\n";
        return 1;
    }
}
