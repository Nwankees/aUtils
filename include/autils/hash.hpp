#pragma once

#include <filesystem>
#include <string>

namespace autils {

std::string sha256File(const std::filesystem::path& path);
std::string sha256Text(const std::string& text);

} // namespace autils
