#pragma once
#include <fstream>
#include <iostream>
#include <mutex>
#include <string_view>
namespace nexus {
enum class Level : unsigned char { Debug, Info, Warning, Error };
/// Serializes a complete record to both destinations.
class Log {
    std::mutex mutex;
    std::ofstream file;
    Level threshold;

  public:
    explicit Log(const char* path = "Nexus.log", Level minimum = Level::Info)
        : file(path, std::ios::app), threshold(minimum) {
        if (!file)
            std::cerr << "Cannot open log file " << path << '\n';
    }
    void write(Level level, std::string_view category, std::string_view text) {
        if (level < threshold)
            return;
        constexpr const char* names[] = {"DEBUG", "INFO", "WARN", "ERROR"};
        std::lock_guard lock(mutex);
        auto print = [&](std::ostream& out) {
            out << '[' << names[static_cast<unsigned>(level)] << "][" << category << "] " << text
                << '\n'
                << std::flush;
        };
        print(std::clog);
        if (file)
            print(file);
    }
};
} // namespace nexus
