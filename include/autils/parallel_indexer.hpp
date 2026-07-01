#pragma once

#include "autils/models.hpp"

#include <filesystem>
#include <vector>

namespace autils {

struct IndexStats {
    std::size_t filesIndexed = 0;
    double elapsedSeconds = 0.0;
    double filesPerSecond = 0.0;
};

struct IndexResult {
    std::vector<FileRecord> records;
    IndexStats stats;
};

class ParallelIndexer {
public:
    explicit ParallelIndexer(std::size_t workerCount = 0);

    IndexResult index(const std::filesystem::path& root,
                      const std::filesystem::path& indexFile = defaultIndexPath()) const;

    static std::vector<FileRecord> load(const std::filesystem::path& indexFile = defaultIndexPath());
    static std::filesystem::path defaultIndexPath();

private:
    std::size_t workerCount_;
};

} // namespace autils
