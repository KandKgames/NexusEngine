#include "core/Application.hpp"
#include "core/Memory.hpp"
#include "math/Math.hpp"
#include <atomic>
#include <gtest/gtest.h>
#include <numbers>
using namespace nexus;
namespace {
struct Position {
    int x;
};
struct Speed {
    int x;
};
TEST(World, Generation) {
    World w;
    auto a = w.create(Position{1});
    EXPECT_TRUE(w.destroy(a));
    auto b = w.create();
    EXPECT_EQ(a.index, b.index);
    EXPECT_NE(a.id(), b.id());
    EXPECT_FALSE(w.destroy(a));
    EXPECT_FALSE(w.add(a, Position{3}));
    EXPECT_EQ(w.get<Position>(a), nullptr);
    EXPECT_TRUE(w.alive(b));
    EXPECT_FALSE(w.create(Position{}, Position{}));
}
TEST(World, MigrationAndSwap) {
    World w;
    auto a = w.create(Position{5});
    auto b = w.create(Position{7});
    auto c = w.create(Speed{3}, Position{9});
    ASSERT_TRUE(w.add(a, Speed{2}));
    EXPECT_FALSE(w.add(a, Speed{8}));
    EXPECT_EQ(w.get<Position>(b)->x, 7);
    int count = 0;
    w.each<Position, Speed>([&](Entity e, Position& p, const Speed& s) {
        ++count;
        p.x += s.x;
        EXPECT_FALSE(w.destroy(e));
        EXPECT_FALSE(w.create());
    });
    EXPECT_EQ(count, 2);
    EXPECT_TRUE(w.remove<Speed>(c));
    EXPECT_FALSE(w.remove<Speed>(c));
    EXPECT_EQ(w.get<Position>(c)->x, 12);
    EXPECT_EQ(w.get<Position>(a)->x, 7);
    EXPECT_EQ(w.get<Speed>(a)->x, 2);
    EXPECT_TRUE(w.destroy(b));
    EXPECT_EQ(w.get<Position>(c)->x, 12);
}
TEST(World, ManyRows) {
    World w;
    std::vector<Entity> ids;
    ids.reserve(4096);
    for (int i = 0; i < 4096; ++i)
        ids.push_back(w.create(Position{i}));
    for (int i = 0; i < 4096; i += 2)
        ASSERT_TRUE(w.add(ids[i], Speed{i}));
    for (int i = 0; i < 4096; i += 3)
        ASSERT_TRUE(w.destroy(ids[i]));
    int count = 0;
    w.each<Position>([&](Entity e, Position& p) {
        ++count;
        EXPECT_EQ(e, ids[p.x]);
        EXPECT_NE(p.x % 3, 0);
        EXPECT_EQ(w.get<Speed>(e) != nullptr, p.x % 2 == 0);
    });
    EXPECT_EQ(count, 2730);
}
TEST(Math, Transform) {
    Vec3 x{1, 0, 0};
    EXPECT_FLOAT_EQ(x.cross({0, 1, 0}).z, 1);
    EXPECT_FLOAT_EQ(Vec3{}.normalized().length(), 0);
    auto q = Quat::axisAngle({0, 0, 2}, std::numbers::pi_v<float> / 2);
    EXPECT_NEAR((q * q).rotate(x).x, -1, 1e-5);
    auto m = Transform{{3, 4, 0}, q, {2, 1, 1}}.matrix();
    auto p = (Transform{{1, 0, 0}}.matrix() * m).point(x);
    EXPECT_NEAR(p.x, 4, 1e-5);
    EXPECT_NEAR(p.y, 6, 1e-5);
}
TEST(Core, Clock) {
    Time t;
    int calls = 0;
    auto step = [&](float dt) {
        ++calls;
        EXPECT_FLOAT_EQ(dt, float(Time::step));
    };
    t.advance(-1, step);
    t.advance(Time::step / 2, step);
    EXPECT_EQ(calls, 0);
    t.advance(Time::step / 2, step);
    EXPECT_EQ(calls, 1);
    t.advance(100, step);
    EXPECT_EQ(t.count(), 16u);
    EXPECT_LT(t.alpha(), 1);
}
TEST(Core, Subscriptions) {
    Events events;
    int sum = 0;
    Events::Subscription second;
    auto first = events.subscribe<int>([&](int i) {
        sum += i;
        if (!second)
            second = events.subscribe<int>([&](int value) { sum += value * 2; });
    });
    events.publish(3);
    EXPECT_EQ(sum, 3);
    first.reset();
    events.publish(2);
    EXPECT_EQ(sum, 7);
    second.reset();
    events.publish(2);
    EXPECT_EQ(sum, 7);
}
TEST(Core, Memory) {
    FreeList<std::string, 1> list;
    auto* a = list.emplace("a");
    ASSERT_TRUE(a);
    EXPECT_FALSE(list.emplace("b"));
    EXPECT_TRUE(list.erase(a));
    EXPECT_FALSE(list.erase(a));
    EXPECT_EQ(list.emplace("c"), a);
    alignas(64) std::byte bytes[256];
    Arena arena(bytes, sizeof bytes, std::pmr::null_memory_resource());
    auto* p = arena.allocate(16, 64);
    arena.release();
    EXPECT_EQ(arena.allocate(16, 64), p);
    Pool pool;
    std::pmr::vector<int> data(&pool);
    data.push_back(4);
    EXPECT_EQ(data.front(), 4);
}
TEST(Core, DrainJobs) {
    std::atomic<int> done{};
    {
        Jobs jobs(3);
        for (int i = 0; i < 500; ++i)
            jobs.submit([&] { ++done; });
    }
    EXPECT_EQ(done.load(), 500);
}
TEST(Core, Resources) {
    Jobs jobs(1);
    ResourceManager assets(jobs);
    auto file = assets.load(__FILE__);
    EXPECT_EQ(file, assets.load(__FILE__));
    auto bytes = file->get();
    ASSERT_TRUE(bytes);
    EXPECT_FALSE(bytes->empty());
    EXPECT_FALSE(assets.load("missing.nexus-test-file")->get());
    file.reset();
    assets.collect();
    EXPECT_FALSE(bytes->empty());
}
TEST(Core, LevelFilter) {
    const char* path = "test-level.log";
    std::filesystem::remove(path);
    {
        Log log(path, Level::Warning);
        log.write(Level::Debug, "Test", "skip");
        log.write(Level::Error, "Test", "keep");
    }
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    EXPECT_EQ(line, "[ERROR][Test] keep");
}
} // namespace
