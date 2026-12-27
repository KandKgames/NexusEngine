#pragma once
#include "animation/Animator.hpp"
#include "audio/Audio.hpp"
#include "core/Time.hpp"
#include "ecs/World.hpp"
#include "input/Input.hpp"
#include "renderer/Geometry.hpp"
#include "scripting/Scripts.hpp"
namespace nx {
/// The simulation owns its scene copy. Stopping PIE discards transient changes.
struct Simulation {
    Scene scene;
    struct Track {
        Node* node;
    };
    nexus::World world;
    std::unique_ptr<Physics> physics;
    std::unique_ptr<Audio> audio;
    Scripts& scripts;
    nexus::Time clock;
    bool paused{};
    Simulation(const Scene& source, Geometry& geo, Scripts& module)
        : scene(source), physics(Physics::create(scene, geo)), audio(Audio::create(scene)),
          scripts(module) {
        for (auto& [id, n] : scene.nodes)
            if (!n.keys.empty() && !n.dynamic)
                world.create(Track{&n});
        scripts.start(scene, *physics);
    }
    ~Simulation() { scripts.stop(); }
    void pause() {
        paused = !paused;
        if (audio)
            audio->pause(paused);
    }
    void update(float dt, const Input& input) {
        if (paused)
            return;
        scripts.movement = input.movement;
        scripts.jump = input.jump;
        scripts.update(dt, false);
        world.each<Track>([&](nexus::Entity, Track& track) {
            auto& n = *track.node;
            float end = n.keys.back().time;
            n.position =
                sample(n.keys, n.loop && end > 0 ? std::fmod(scripts.time, end) : scripts.time);
        });
        clock.advance(dt, [&](float fixed) {
            scripts.update(fixed, true);
            physics->step(scene, fixed);
            scripts.contacts();
        });
        if (audio) {
            View view;
            view.game(scene);
            audio->update(scene, view);
        }
    }
};
} // namespace nx
