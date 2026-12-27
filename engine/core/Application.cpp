#include "core/Application.hpp"
#ifdef NEXUS_WINDOW
#include "platform/Window.hpp"
#endif
namespace nexus {
int Application::run(RunOptions options) {
    auto update = [&](float dt) { fixedUpdate(dt); };
    if (options.headless) {
        if (!options.limit) {
            log.write(Level::Error, "Core", "Missing tick limit");
            return 2;
        }
        while (time.count() < options.limit)
            time.advance(Time::step, update);
    } else {
#ifdef NEXUS_WINDOW
        Window window;
        if (!window) {
            log.write(Level::Error, "Platform", "GLFW window unavailable");
            return 1;
        }
        time.sample();
        while (window.poll()) {
            double dt = time.sample();
            if (options.limit)
                dt = std::min(dt, (options.limit - time.count()) * Time::step);
            time.advance(dt, update);
            window.title(("Nexus Engine | " + status() + " | Esc to quit").c_str());
            if (options.limit && time.count() >= options.limit)
                break;
        }
#else
        log.write(Level::Error, "Core", "Built without GLFW. Use --headless 120");
        return 1;
#endif
    }
    log.write(Level::Info, "Core", status());
    return 0;
}
} // namespace nexus
