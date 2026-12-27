#pragma once
#include "core/Jobs.hpp"
#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace nexus {
/// MVP byte loader. Hold the returned handle to retain and share the future.
/// A null payload denotes an I/O failure. Jobs must outlive the manager.
class ResourceManager {
  public:
    using Bytes = std::shared_ptr<const std::vector<char>>;
    using Request = std::shared_future<Bytes>;
    using Handle = std::shared_ptr<const Request>;
    explicit ResourceManager(Jobs& pool) : jobs(pool) {}
    Handle load(const std::filesystem::path& path) {
        std::error_code ec;
        auto key = std::filesystem::absolute(path, ec);
        if (ec)
            key = path;
        std::lock_guard lock(mutex);
        auto& entry = cache[key];
        if (auto current = entry.lock())
            return current;
        auto request = std::make_shared<Request>(
            jobs.submit([key]() -> Bytes {
                    std::ifstream f(key, std::ios::binary | std::ios::ate);
                    auto size = static_cast<std::streamoff>(f.tellg());
                    if (size < 0)
                        return {};
                    auto data = std::make_shared<std::vector<char>>(static_cast<std::size_t>(size));
                    f.seekg(0);
                    if (size && !f.read(data->data(), size))
                        return {};
                    return data;
                })
                .share());
        entry = request;
        return request;
    }
    void collect() {
        std::lock_guard lock(mutex);
        std::erase_if(cache, [](auto& item) { return item.second.expired(); });
    }

  private:
    Jobs& jobs;
    std::mutex mutex;
    std::unordered_map<std::filesystem::path, std::weak_ptr<const Request>> cache;
};
} // namespace nexus
