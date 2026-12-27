#include "core/Application.hpp"
#include "math/Math.hpp"
#include <charconv>
#include <iomanip>
#include <sstream>
using namespace nexus;
struct Velocity {
    Vec3 value;
};
struct Second {
    std::uint64_t number;
};
class Demo final : public Application {
    Entity player = world.create(Transform{}, Velocity{{1, 0, 0}});
    Events::Subscription report = events.subscribe<Second>(
        [this](const Second&) { log.write(Level::Info, "Simulation", status()); });
    float x{};
    void fixedUpdate(float dt) override {
        world.each<Transform, Velocity>([dt](Entity, Transform& t, const Velocity& v) {
            t.position = t.position + v.value * dt;
        });
        x = world.get<Transform>(player)->position.x;
        if (time.count() % 60 == 0)
            events.publish(Second{time.count() / 60});
    }
    std::string status() const override {
        std::ostringstream s;
        s << "ticks=" << time.count() << " x=" << std::fixed << std::setprecision(2) << x;
        return s.str();
    }
};
int main(int argc, char** argv) {
    RunOptions options;
    if (argc != 1) {
        std::string_view mode = argv[1];
        if (argc != 3 || (mode != "--headless" && mode != "--window")) {
            std::cerr << "Usage: NexusSample [--headless N | --window N]\n";
            return 2;
        }
        options.headless = mode == "--headless";
        std::string_view n = argv[2];
        auto end = n.data() + n.size();
        auto [p, ec] = std::from_chars(n.data(), end, options.limit);
        if (ec != std::errc{} || p != end || !options.limit) {
            std::cerr << "Expected positive tick count\n";
            return 2;
        }
    }
    return Demo{}.run(options);
}
