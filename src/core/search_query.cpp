#include "autils/search_query.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace autils {
namespace {

std::string lowerCopy(std::string value) {
    std::ranges::transform(value, value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::uintmax_t parseSize(std::string value) {
    value = lowerCopy(value);
    std::uintmax_t multiplier = 1;
    if (value.ends_with("kb")) {
        multiplier = 1024ULL;
        value.resize(value.size() - 2);
    } else if (value.ends_with("mb")) {
        multiplier = 1024ULL * 1024ULL;
        value.resize(value.size() - 2);
    } else if (value.ends_with("gb")) {
        multiplier = 1024ULL * 1024ULL * 1024ULL;
        value.resize(value.size() - 2);
    } else if (value.ends_with("b")) {
        value.resize(value.size() - 1);
    }
    return static_cast<std::uintmax_t>(std::stoull(value)) * multiplier;
}

std::string extensionWithoutDot(const std::filesystem::path& path) {
    std::string ext = path.extension().string();
    if (!ext.empty() && ext.front() == '.') {
        ext.erase(ext.begin());
    }
    return lowerCopy(ext);
}

} // namespace

SearchQuery SearchQuery::parse(const std::string& input) {
    SearchQuery query;
    std::istringstream parts(input);
    std::string token;
    while (parts >> token) {
        if (token.starts_with("name:")) {
            query.name_ = lowerCopy(token.substr(5));
        } else if (token.starts_with("type:")) {
            std::string type = token.substr(5);
            if (!type.empty() && type.front() == '.') {
                type.erase(type.begin());
            }
            query.type_ = lowerCopy(type);
        } else if (token.starts_with("size>")) {
            query.minSize_ = parseSize(token.substr(5));
        }
    }
    return query;
}

bool SearchQuery::matches(const FileRecord& record) const {
    if (name_) {
        const std::string filename = lowerCopy(record.path.filename().string());
        if (filename.find(*name_) == std::string::npos) {
            return false;
        }
    }
    if (type_) {
        const std::string ext = extensionWithoutDot(record.path);
        const std::string mime = lowerCopy(record.mimeType);
        if (ext != *type_ && mime.find(*type_) == std::string::npos) {
            return false;
        }
    }
    if (minSize_ && record.size <= *minSize_) {
        return false;
    }
    return true;
}

std::vector<FileRecord> SearchQuery::filter(const std::vector<FileRecord>& records) const {
    std::vector<FileRecord> results;
    for (const FileRecord& record : records) {
        if (matches(record)) {
            results.push_back(record);
        }
    }
    return results;
}

} // namespace autils
