#include "autils/parallel_indexer.hpp"

#include "autils/hash.hpp"
#include "autils/timer.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <fstream>
#include <future>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace autils {
namespace {

std::string escapeJson(const std::string& value) {
    std::string escaped;
    for (const char c : value) {
        switch (c) {
        case '\\':
            escaped += "\\\\";
            break;
        case '"':
            escaped += "\\\"";
            break;
        case '\n':
            escaped += "\\n";
            break;
        case '\r':
            escaped += "\\r";
            break;
        case '\t':
            escaped += "\\t";
            break;
        default:
            escaped.push_back(c);
            break;
        }
    }
    return escaped;
}

std::string unescapeJson(const std::string& value) {
    std::string out;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            out.push_back(value[i]);
            continue;
        }
        const char next = value[++i];
        if (next == 'n') {
            out.push_back('\n');
        } else if (next == 'r') {
            out.push_back('\r');
        } else if (next == 't') {
            out.push_back('\t');
        } else {
            out.push_back(next);
        }
    }
    return out;
}

std::string lowerCopy(std::string value) {
    std::ranges::transform(value, value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string mimeTypeFor(const std::filesystem::path& path) {
    std::string ext = lowerCopy(path.extension().string());
    if (!ext.empty() && ext.front() == '.') {
        ext.erase(ext.begin());
    }
    if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "webp") {
        return "image/" + ext;
    }
    if (ext == "mp4" || ext == "mkv" || ext == "mov" || ext == "avi") {
        return "video/" + ext;
    }
    if (ext == "mp3" || ext == "flac" || ext == "wav" || ext == "m4a") {
        return "audio/" + ext;
    }
    if (ext == "pdf") {
        return "application/pdf";
    }
    if (ext == "txt" || ext == "md" || ext == "csv" || ext == "json") {
        return "text/" + ext;
    }
    return ext.empty() ? "application/octet-stream" : "application/" + ext;
}

std::int64_t modifiedSeconds(const std::filesystem::path& path) {
    const auto value = std::filesystem::last_write_time(path).time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(value).count();
}

FileRecord makeRecord(const std::filesystem::path& path) {
    FileRecord record;
    record.path = std::filesystem::absolute(path).lexically_normal();
    record.size = std::filesystem::file_size(path);
    record.modified = modifiedSeconds(path);
    record.hash = sha256File(path);
    record.mimeType = mimeTypeFor(path);
    return record;
}

std::string extractString(const std::string& line, const std::string& key) {
    const std::string marker = "\"" + key + "\":\"";
    const std::size_t start = line.find(marker);
    if (start == std::string::npos) {
        return {};
    }
    std::string value;
    bool escaping = false;
    for (std::size_t i = start + marker.size(); i < line.size(); ++i) {
        const char c = line[i];
        if (escaping) {
            value.push_back('\\');
            value.push_back(c);
            escaping = false;
        } else if (c == '\\') {
            escaping = true;
        } else if (c == '"') {
            break;
        } else {
            value.push_back(c);
        }
    }
    return unescapeJson(value);
}

std::uintmax_t extractUnsigned(const std::string& line, const std::string& key) {
    const std::string marker = "\"" + key + "\":";
    const std::size_t start = line.find(marker);
    if (start == std::string::npos) {
        return 0;
    }
    const std::size_t valueStart = start + marker.size();
    const std::size_t valueEnd = line.find_first_of(",}", valueStart);
    return static_cast<std::uintmax_t>(std::stoull(line.substr(valueStart, valueEnd - valueStart)));
}

std::int64_t extractSigned(const std::string& line, const std::string& key) {
    const std::string marker = "\"" + key + "\":";
    const std::size_t start = line.find(marker);
    if (start == std::string::npos) {
        return 0;
    }
    const std::size_t valueStart = start + marker.size();
    const std::size_t valueEnd = line.find_first_of(",}", valueStart);
    return static_cast<std::int64_t>(std::stoll(line.substr(valueStart, valueEnd - valueStart)));
}

void writeIndex(const std::filesystem::path& indexFile,
                const std::filesystem::path& root,
                const std::vector<FileRecord>& records) {
    if (!indexFile.parent_path().empty()) {
        std::filesystem::create_directories(indexFile.parent_path());
    }

    std::ofstream out(indexFile, std::ios::binary | std::ios::trunc);
    if (!out) {
        throw std::runtime_error("unable to write index: " + indexFile.string());
    }

    out << "{\n";
    out << "  \"root\":\"" << escapeJson(std::filesystem::absolute(root).string()) << "\",\n";
    out << "  \"files\":[\n";
    for (std::size_t i = 0; i < records.size(); ++i) {
        const FileRecord& record = records[i];
        out << "    {\"path\":\"" << escapeJson(record.path.string())
            << "\",\"size\":" << record.size
            << ",\"modified\":" << record.modified
            << ",\"hash\":\"" << record.hash
            << "\",\"mime_type\":\"" << escapeJson(record.mimeType)
            << "\",\"device_id\":\"" << escapeJson(record.deviceId) << "\"}";
        if (i + 1 != records.size()) {
            out << ",";
        }
        out << "\n";
    }
    out << "  ]\n";
    out << "}\n";
}

} // namespace

ParallelIndexer::ParallelIndexer(std::size_t workerCount) : workerCount_(workerCount) {
    if (workerCount_ == 0) {
        auto hardware = std::async(std::launch::async, [] {
            return std::thread::hardware_concurrency();
        });
        workerCount_ = std::max(1U, hardware.get());
    }
}

IndexResult ParallelIndexer::index(const std::filesystem::path& root,
                                   const std::filesystem::path& indexFile) const {
    if (!std::filesystem::exists(root)) {
        throw std::runtime_error("index root does not exist: " + root.string());
    }

    Timer timer;
    std::vector<std::filesystem::path> paths;
    if (std::filesystem::is_regular_file(root)) {
        paths.push_back(root);
    } else {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
            if (entry.is_regular_file()) {
                paths.push_back(entry.path());
            }
        }
    }

    std::vector<FileRecord> records(paths.size());
    std::atomic_size_t next{0};
    std::mutex errorMutex;
    std::vector<std::string> errors;
    std::vector<std::jthread> workers;
    const std::size_t workerCount = std::min(workerCount_, std::max<std::size_t>(1, paths.size()));

    for (std::size_t worker = 0; worker < workerCount; ++worker) {
        workers.emplace_back([&] {
            for (;;) {
                const std::size_t index = next.fetch_add(1);
                if (index >= paths.size()) {
                    break;
                }
                try {
                    records[index] = makeRecord(paths[index]);
                } catch (const std::exception& ex) {
                    std::lock_guard lock(errorMutex);
                    errors.push_back(paths[index].string() + ": " + ex.what());
                }
            }
        });
    }

    workers.clear();
    if (!errors.empty()) {
        throw std::runtime_error("indexing failed for " + std::to_string(errors.size()) + " file(s): " + errors.front());
    }

    std::ranges::sort(records, {}, &FileRecord::path);
    writeIndex(indexFile, root, records);

    const double elapsed = timer.elapsedSeconds();
    return IndexResult{
        records,
        IndexStats{records.size(), elapsed, Timer::throughput(records.size(), elapsed)}
    };
}

std::vector<FileRecord> ParallelIndexer::load(const std::filesystem::path& indexFile) {
    std::ifstream input(indexFile, std::ios::binary);
    if (!input) {
        throw std::runtime_error("unable to read index: " + indexFile.string());
    }

    std::vector<FileRecord> records;
    std::string line;
    while (std::getline(input, line)) {
        if (line.find("\"path\"") == std::string::npos) {
            continue;
        }
        FileRecord record;
        record.path = extractString(line, "path");
        record.size = extractUnsigned(line, "size");
        record.modified = extractSigned(line, "modified");
        record.hash = extractString(line, "hash");
        record.mimeType = extractString(line, "mime_type");
        record.deviceId = extractString(line, "device_id");
        records.push_back(record);
    }
    return records;
}

std::filesystem::path ParallelIndexer::defaultIndexPath() {
    return std::filesystem::current_path() / ".autils" / "index.json";
}

} // namespace autils
