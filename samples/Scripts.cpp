#include "scripting/Script.hpp"
using namespace nx;
struct Rotator : ScriptComponent {
    void OnUpdate(float dt) override { api.rotation->y += dt * 45 * api.speed; }
};
struct PlayerController : ScriptComponent {
    void OnFixedUpdate(float) override {
        api.velocity->x = api.movement.x * 4 * api.speed;
        api.velocity->z = api.movement.y * 4 * api.speed;
        if (api.jump && glm::abs(api.velocity->y) < .05f)
            api.velocity->y = 5;
    }
};
struct Spawner : ScriptComponent {
    float timer{};
    void OnUpdate(float dt) override {
        timer += dt * api.speed;
        if (timer >= 2) {
            timer = 0;
            api.spawn(api.host, *api.position);
        }
    }
};
struct CameraFollow : ScriptComponent {
    void OnUpdate(float dt) override {
        glm::vec3 target;
        if (api.lookup(api.host, "Player", &target))
            *api.position = glm::mix(*api.position, target + glm::vec3(0, 3, 7),
                                     glm::min(1.f, dt * api.speed * 5));
    }
};
NEXUS_MODULE(NEXUS_SCRIPT(PlayerController), NEXUS_SCRIPT(Rotator), NEXUS_SCRIPT(Spawner),
             NEXUS_SCRIPT(CameraFollow))
