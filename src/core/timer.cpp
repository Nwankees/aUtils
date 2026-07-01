#include "autils/timer.hpp"

#include <iomanip>
#include <sstream>

namespace autils {

Timer::Timer() : start_(std::chrono::steady_clock::now()) {}

double Timer::elapsedSeconds() const {
    const auto elapsed = std::chrono::steady_clock::now() - start_;
    return std::chrono::duration<double>(elapsed).count();
}

std::string Timer::formatSeconds(double seconds) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << seconds;
    return out.str();
}

double Timer::throughput(std::size_t items, double seconds) {
    if (seconds <= 0.0) {
        return 0.0;
    }
    return static_cast<double>(items) / seconds;
}

} // namespace autils
