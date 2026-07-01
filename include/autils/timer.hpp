#pragma once

#include <chrono>
#include <string>

namespace autils {

class Timer {
public:
    Timer();

    double elapsedSeconds() const;
    static std::string formatSeconds(double seconds);
    static double throughput(std::size_t items, double seconds);

private:
    std::chrono::steady_clock::time_point start_;
};

} // namespace autils
