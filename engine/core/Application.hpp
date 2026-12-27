#pragma once
#include "assets/ResourceManager.hpp"
#include "core/Events.hpp"
#include "core/Log.hpp"
#include "core/Time.hpp"
#include "ecs/World.hpp"
#include <string>
namespace nexus {
struct RunOptions {
    bool headless{};
    std::uint64_t limit{};
};
/// One run per instance. Hook methods execute on the calling thread.
class Application {
  protected:
    Log log;
    Events events;
    World world;
    Time time;
    Jobs jobs;
    ResourceManager resources{jobs};
    virtual void fixedUpdate(float dt) = 0;
    virtual std::string status() const = 0;

  public:
    virtual ~Application() = default;
    int run(RunOptions options = {});
};
} // namespace nexus
