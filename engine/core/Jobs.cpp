#include "core/Jobs.hpp"
namespace nexus {
Jobs::Jobs(unsigned count) : queues(count ? count : 1) {
    for (std::size_t i = 0; i < queues.size(); ++i)
        workers.emplace_back([this, i](const std::stop_token& stop) { run(i, stop); });
}
void Jobs::run(std::size_t index, const std::stop_token& stop) {
    for (;;) {
        Task task;
        {
            std::unique_lock lock(mutex);
            if (!ready.wait(lock, stop, [this] { return pending != 0; }))
                return;
            auto i = index;
            while (queues[i].empty())
                i = (i + 1) % queues.size();
            auto& q = queues[i];
            if (i == index) {
                task = std::move(q.back());
                q.pop_back();
            } else {
                task = std::move(q.front());
                q.pop_front();
            }
            --pending;
        }
        task();
    }
}
} // namespace nexus
