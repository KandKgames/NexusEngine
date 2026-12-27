#pragma once
#include <condition_variable>
#include <deque>
#include <future>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
namespace nexus {
/// Worker-local LIFO queues with FIFO stealing. Destruction drains pending tasks.
/// Do not wait on tasks from the same pool inside a worker.
class Jobs {
    using Task = std::packaged_task<void()>;
    std::mutex mutex;
    std::condition_variable_any ready;
    std::vector<std::deque<Task>> queues;
    std::size_t next{}, pending{};
    std::vector<std::jthread> workers;
    void run(std::size_t index, const std::stop_token& stop);

  public:
    explicit Jobs(unsigned count = 2);
    template <class F> auto submit(F&& fn) {
        std::packaged_task<std::invoke_result_t<std::decay_t<F>&>()> work(std::forward<F>(fn));
        auto result = work.get_future();
        {
            std::lock_guard lock(mutex);
            queues[next++ % queues.size()].emplace_back(
                [job = std::move(work)]() mutable { job(); });
            ++pending;
        }
        ready.notify_one();
        return result;
    }
};
} // namespace nexus
