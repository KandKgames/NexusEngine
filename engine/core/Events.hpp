#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <typeindex>
#include <unordered_map>
#include <vector>
namespace nexus {
/// Synchronous, single-threaded bus. Release the subscription to disconnect.
/// New subscriptions take effect on the next publish.
class Events {
    struct Listener {
        std::function<void(const void*)> invoke;
    };
    std::unordered_map<std::type_index, std::vector<std::weak_ptr<Listener>>> channels;

  public:
    using Subscription = std::shared_ptr<const void>;
    template <class E, class F> [[nodiscard]] Subscription subscribe(F&& fn) {
        auto listener =
            std::make_shared<Listener>(Listener{[f = std::forward<F>(fn)](const void* p) mutable {
                std::invoke(f, *static_cast<const E*>(p));
            }});
        auto& list = channels[typeid(E)];
        std::erase_if(list, [](auto& w) { return w.expired(); });
        list.push_back(listener);
        return listener;
    }
    template <class E> void publish(const E& event) {
        auto it = channels.find(typeid(E));
        if (it == channels.end())
            return;
        auto snapshot = it->second;
        for (auto& weak : snapshot)
            if (auto p = weak.lock())
                p->invoke(&event);
    }
};
} // namespace nexus
