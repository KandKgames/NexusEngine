#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
namespace nx {
using namespace glm;
namespace fs = std::filesystem;
using Id = unsigned;
enum Shape { Empty, Box, Sphere, Plane, Model, Camera, Sun, Capsule };
struct Key {
    float time{};
    vec3 value{};
};
struct Node {
    Id id{}, parent{};
    std::string name = "Entity", asset, script, sound, prefab, texture, lodAsset;
    float lodDistance = 25;
    int shape = Box;
    int clip = 0, layer = 1;
    float mixWeight = 0;
    bool additive = false, rootMotion = false;
    bool visible = true, body = false, dynamic = false, trigger = false, loop = false;
    vec3 position{}, rotation{}, scale{1}, color{.25f, .54f, .95f}, velocity{};
    float roughness = .35f, metallic = .12f, emission{}, volume = .5f, speed = 1;
    std::vector<Key> keys;
    mat4 local() const {
        return translate(mat4(1), position) * mat4_cast(quat(radians(rotation))) *
               glm::scale(mat4(1), scale);
    }
    /// Shared field list drives serialization and inspector editors.
    template <class F> void reflect(F f) {
#define NEXUS_REFLECT(field) f(#field, field)
        NEXUS_REFLECT(name);
        NEXUS_REFLECT(visible);
        NEXUS_REFLECT(shape);
        NEXUS_REFLECT(position);
        NEXUS_REFLECT(rotation);
        NEXUS_REFLECT(scale);
        NEXUS_REFLECT(color);
        NEXUS_REFLECT(roughness);
        NEXUS_REFLECT(metallic);
        NEXUS_REFLECT(emission);
        NEXUS_REFLECT(texture);
        NEXUS_REFLECT(asset);
        NEXUS_REFLECT(lodAsset);
        NEXUS_REFLECT(lodDistance);
        NEXUS_REFLECT(clip);
        NEXUS_REFLECT(layer);
        NEXUS_REFLECT(mixWeight);
        NEXUS_REFLECT(additive);
        NEXUS_REFLECT(rootMotion);
        NEXUS_REFLECT(body);
        NEXUS_REFLECT(dynamic);
        NEXUS_REFLECT(trigger);
        NEXUS_REFLECT(velocity);
        NEXUS_REFLECT(script);
        NEXUS_REFLECT(speed);
        NEXUS_REFLECT(sound);
        NEXUS_REFLECT(volume);
        NEXUS_REFLECT(loop);
        NEXUS_REFLECT(prefab);
#undef NEXUS_REFLECT
    }
};
struct Scene {
    std::map<Id, Node> nodes;
    Id next = 1;
    std::string environment;
    float cutoff = 20000, reverb = 0;
    float gravity = -9.81f, exposure = 1, master = 1;
    bool cascades = false, ao = true, bloom = true, fxaa = true, shadows = true;
    Node& add(int shape, std::string name, vec3 p = {}, vec3 s = vec3(1)) {
        auto& n = nodes[next];
        n.id = next++;
        n.shape = shape;
        n.name = std::move(name);
        n.position = p;
        n.scale = s;
        return n;
    }
    Node* find(Id id) {
        auto it = nodes.find(id);
        return it == nodes.end() ? nullptr : &it->second;
    }
    bool reparent(Id id, Id parent);
    mat4 matrix(Id id) const;
    void erase(Id id);
    Id insert(const Scene& source, Id root = 0, Id parent = 0);
    Scene subtree(Id id) const;
    bool save(const fs::path& path) const;
    bool load(const fs::path& path);
    static Scene sample();
};
struct View {
    vec3 eye{6, 4.7f, 9}, target{0, .9f, 0};
    bool ortho = false;
    float span = 8;
    mat4 view() const { return lookAt(eye, target, vec3(0, 1, 0)); }
    mat4 project(float aspect) const {
        return ortho ? glm::ortho(-aspect * span / 2, aspect * span / 2, -span / 2, span / 2, .01f,
                                  500.f)
                     : perspective(radians(47.f), aspect, .01f, 500.f);
    }
    void game(const Scene& scene) {
        for (auto& [id, n] : scene.nodes)
            if (n.shape == Camera && n.visible) {
                auto m = scene.matrix(id);
                eye = vec3(m[3]);
                target = eye - vec3(m[2]);
                break;
            }
    }
};
} // namespace nx
