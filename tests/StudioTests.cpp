#include "scene/Simulation.hpp"
#include <gtest/gtest.h>
#include <fstream>
using namespace nx;
TEST(Audio, OfflineStreaming) {
    // Short PCM impulse verifies decoding and the bus without opening a speaker device.
    const char* path = "impulse-test.wav";
    std::ofstream out(path, std::ios::binary);
    auto field = [&](unsigned value, int bytes) {
        for (int i = 0; i < bytes; i++)
            out.put(char((value >> (8 * i)) & 255));
    };
    out.write("RIFF", 4);
    field(36 + 4096, 4);
    out.write("WAVEfmt ", 8);
    field(16, 4);
    field(1, 2);
    field(1, 2);
    field(48000, 4);
    field(96000, 4);
    field(2, 2);
    field(16, 2);
    out.write("data", 4);
    field(4096, 4);
    for (int i = 0; i < 2048; i++)
        field(i == 100 ? 16000 : 0, 2);
    out.close();
    Scene s;
    s.reverb = .3f;
    s.cutoff = 7000;
    auto& source = s.add(Empty, "Test", {5, 4, 8});
    source.sound = path;
    source.loop = true;
    auto engine = Audio::create(s, true);
    ASSERT_TRUE(engine);
    float frames[2048]{};
    ASSERT_TRUE(engine->mix(frames, 1024));
    EXPECT_TRUE(
        std::ranges::any_of(frames, [](float sample) { return std::abs(sample) > .00001f; }));
    engine.reset();
    fs::remove(path);
}
TEST(Scene, TransactionalLoad) {
    auto s = Scene::sample();
    ASSERT_TRUE(s.reparent(3, 2));
    ASSERT_FALSE(s.reparent(2, 3));
    auto root = s.insert(s, 2);
    ASSERT_TRUE(s.find(root));
    EXPECT_EQ(s.subtree(root).nodes.size(), 2u);
    s.nodes[3].keys = {{0, {1, 2, 3}}, {1, {2, 3, 4}}};
    ASSERT_TRUE(s.save("roundtrip.scene"));
    Scene t;
    ASSERT_TRUE(t.load("roundtrip.scene"));
    EXPECT_EQ(t.nodes.at(3).keys.size(), 2u);
    std::ofstream("roundtrip.scene")
        << R"({"format":1,"nodes":[{"id":1,"parent":2},{"id":2,"parent":1}]})";
    EXPECT_FALSE(t.load("roundtrip.scene"));
    EXPECT_EQ(t.nodes.size(), s.nodes.size());
    fs::remove("roundtrip.scene");
}
TEST(Physics, FallAndSweep) {
    Scene s;
    auto& floor = s.add(Plane, "Ground", {0, -.5f, 0}, {10, 1, 10});
    floor.body = true;
    auto& b = s.add(Sphere, "Ball", {0, 3, 0});
    b.body = b.dynamic = true;
    Geometry g;
    auto p = Physics::create(s, g);
    EXPECT_EQ(p->cast({2, 3, 0}, {0, -5, 0}), floor.id);
    EXPECT_EQ(p->cast({2, 3, 0}, {0, -5, 0}, .2f), floor.id);
    bool contact = false;
    for (int i = 0; i < 180; i++) {
        p->step(s, 1.f / 60);
        contact |= !p->contacts.empty();
    }
    EXPECT_TRUE(contact);
    EXPECT_NEAR(b.position.y, .5f, .05f);
}
TEST(Scripts, ReloadDuringPlay) {
    Scene source = Scene::sample();
    Geometry g;
    auto lib = fs::absolute(NEXUS_LIBRARY);
    auto temp = lib.parent_path() / ("test-plugin" + lib.extension().string());
    fs::copy_file(lib, temp, fs::copy_options::overwrite_existing);
    Scripts scripts(temp);
    ASSERT_TRUE(scripts.reload());
    EXPECT_EQ(scripts.registry.size(), 4u);
    Simulation sim(source, g, scripts);
    Input input;
    auto before = source.nodes.at(3).rotation.y;
    sim.update(.1f, input);
    EXPECT_GT(sim.scene.nodes.at(3).rotation.y, before);
    EXPECT_EQ(source.nodes.at(3).rotation.y, before);
    ASSERT_TRUE(scripts.reload(true));
    EXPECT_EQ(scripts.live.size(), 1u);
    std::ofstream(temp, std::ios::binary) << "broken";
    EXPECT_FALSE(scripts.reload(true));
    EXPECT_EQ(scripts.live.size(), 1u);
    auto value = sim.scene.nodes.at(3).rotation.y;
    sim.update(.1f, input);
    EXPECT_GT(sim.scene.nodes.at(3).rotation.y, value);
    sim.pause();
    auto t = scripts.time;
    sim.update(.1f, input);
    EXPECT_EQ(scripts.time, t);
    fs::remove(temp);
}
TEST(Animation, TracksAndBones) {
    EXPECT_FLOAT_EQ(sample({{0, {1, 0, 0}}, {2, {5, 0, 0}}}, 1).x, 3);
    Skeleton rig{{-1, 0}, {mat4(1), mat4(1)}};
    Pose a, b;
    a.translation.x = 2;
    b.translation.x = 4;
    EXPECT_FLOAT_EQ(rig.palette({a, b})[1][3].x, 6);
    EXPECT_FLOAT_EQ(blend(a, b, .5f).translation.x, 3);
}
TEST(Rendering, SkinnedRig) {
    Geometry geo;
    Scene scene;
    auto& n = scene.add(Model, "Sway");
    n.asset = (fs::path(NEXUS_TRIANGLE).parent_path() / "Sway.gltf").string();
    auto& mesh = geo.load(n.asset);
    ASSERT_EQ(mesh.rig.clips.size(), 2u);
    ASSERT_EQ(mesh.rig.joints.size(), 2u);
    ASSERT_EQ(mesh.triangles.size(), 72u);
    ASSERT_FALSE(mesh.influences.empty());
    View view;
    auto a = geo.pack(scene, view, 128, 96, {}, false);
    geo.elapsed = 1;
    auto b = geo.pack(scene, view, 128, 96, {}, false);
    ASSERT_EQ(a.size(), b.size());
    EXPECT_NE(a, b);
    size_t start = size_t(b.at(15).y);
    ASSERT_GT(start, 17u);
    EXPECT_EQ(b.at(start).w, b.size());
    EXPECT_LT(b.at(start).x, -.9f);
    n.mixWeight = 1;
    auto c = geo.pack(scene, view, 128, 96, {}, false);
    EXPECT_NE(b, c);
}
TEST(Rendering, ImportAndPick) {
    Geometry geo;
    Scene s;
    auto& n = s.add(Model, "Triangle");
    n.asset = NEXUS_TRIANGLE;
    auto& mesh = geo.load(n.asset);
    ASSERT_EQ(mesh.triangles.size(), 1u);
    View cam;
    cam.eye = {0, 0, 3};
    cam.target = {0, 0, 0};
    EXPECT_EQ(geo.pick(s, cam, 1, {0, 0}), n.id);
    auto packet = geo.pack(s, cam, 96, 96, {}, false);
    EXPECT_EQ(packet.size(), 22u);
    EXPECT_EQ(packet[17].w, 22.f);
}
