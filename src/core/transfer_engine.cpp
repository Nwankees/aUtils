#include "autils/transfer_engine.hpp"

#include "autils/hash.hpp"
#include "autils/timer.hpp"

#include <array>
#include <fstream>
#include <stdexcept>

namespace autils {
namespace {

std::filesystem::path resolveDestination(const std::filesystem::path& source,
                                         const std::filesystem::path& destination) {
    if (std::filesystem::exists(destination) && std::filesystem::is_directory(destination)) {
        return destination / source.filename();
    }
    return destination;
}

std::filesystem::path checkpointPathFor(const std::filesystem::path& destination) {
    std::filesystem::path checkpoint = destination;
    checkpoint += ".checkpoint.json";
    return checkpoint;
}

std::uintmax_t readCheckpoint(const std::filesystem::path& checkpoint) {
    std::ifstream input(checkpoint, std::ios::binary);
    if (!input) {
        return 0;
    }
    std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    const std::string marker = "\"offset\":";
    const std::size_t start = contents.find(marker);
    if (start == std::string::npos) {
        return 0;
    }
    const std::size_t valueStart = start + marker.size();
    const std::size_t valueEnd = contents.find_first_of(",}", valueStart);
    return static_cast<std::uintmax_t>(std::stoull(contents.substr(valueStart, valueEnd - valueStart)));
}

void writeCheckpoint(const std::filesystem::path& checkpoint,
                     const std::filesystem::path& destination,
                     std::uintmax_t offset) {
    std::ofstream output(checkpoint, std::ios::binary | std::ios::trunc);
    output << "{\"file\":\"" << destination.string() << "\",\"offset\":" << offset << "}\n";
}

} // namespace

TransferResult TransferEngine::transfer(const std::filesystem::path& source,
                                        const std::filesystem::path& destination,
                                        ProgressCallback progress) const {
    if (!std::filesystem::is_regular_file(source)) {
        throw std::runtime_error("source is not a file: " + source.string());
    }

    const std::filesystem::path target = resolveDestination(source, destination);
    if (!target.parent_path().empty()) {
        std::filesystem::create_directories(target.parent_path());
    }

    const std::uintmax_t total = std::filesystem::file_size(source);
    const std::filesystem::path checkpoint = checkpointPathFor(target);
    std::uintmax_t offset = readCheckpoint(checkpoint);
    bool resumed = offset > 0;

    if (offset > 0) {
        if (!std::filesystem::exists(target) || std::filesystem::file_size(target) < offset) {
            offset = 0;
            resumed = false;
        } else {
            std::filesystem::resize_file(target, offset);
        }
    }

    std::ifstream input(source, std::ios::binary);
    if (!input) {
        throw std::runtime_error("unable to open source: " + source.string());
    }
    input.seekg(static_cast<std::streamoff>(offset), std::ios::beg);

    std::ofstream output(target, std::ios::binary | (offset == 0 ? std::ios::trunc : std::ios::app));
    if (!output) {
        throw std::runtime_error("unable to open destination: " + target.string());
    }

    Timer timer;
    std::array<char, 1024 * 1024> buffer{};
    std::uintmax_t copied = offset;
    if (progress) {
        progress(copied, total);
    }

    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize count = input.gcount();
        if (count <= 0) {
            break;
        }
        output.write(buffer.data(), count);
        if (!output) {
            writeCheckpoint(checkpoint, target, copied);
            throw std::runtime_error("write failed for destination: " + target.string());
        }
        copied += static_cast<std::uintmax_t>(count);
        writeCheckpoint(checkpoint, target, copied);
        if (progress) {
            progress(copied, total);
        }
    }

    output.close();
    input.close();

    TransferResult result;
    result.bytesTransferred = copied;
    result.elapsedSeconds = timer.elapsedSeconds();
    result.sourceHash = sha256File(source);
    result.destinationHash = sha256File(target);
    result.verified = result.sourceHash == result.destinationHash;
    result.resumed = resumed;

    if (result.verified) {
        std::filesystem::remove(checkpoint);
    }

    return result;
}

} // namespace autils
