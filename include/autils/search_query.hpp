#pragma once

#include "autils/models.hpp"

#include <optional>
#include <string>
#include <vector>

namespace autils {

class SearchQuery {
public:
    static SearchQuery parse(const std::string& input);

    bool matches(const FileRecord& record) const;
    std::vector<FileRecord> filter(const std::vector<FileRecord>& records) const;

private:
    std::optional<std::string> name_;
    std::optional<std::string> type_;
    std::optional<std::uintmax_t> minSize_;
};

} // namespace autils
