#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

namespace autils {

struct TransferResult {
    std::uintmax_t bytesTransferred = 0;
    double elapsedSeconds = 0.0;
    std::string sourceHash;
    std::string destinationHash;
    bool verified = false;
    bool resumed = false;
};

class TransferEngine {
public:
    using ProgressCallback = std::function<void(std::uintmax_t copied, std::uintmax_t total)>;

    TransferResult transfer(const std::filesystem::path& source,
                            const std::filesystem::path& destination,
                            ProgressCallback progress = {}) const;
};

} // namespace autils
