#pragma once
#include "scene/Scene.hpp"
namespace nx {
/// Linear position track. Keys are kept in ascending time order.
inline vec3 sample(const std::vector<Key>& keys, float t) {
    if (keys.empty())
        return {};
    auto b = std::ranges::upper_bound(keys, t, {}, &Key::time);
    if (b == keys.begin())
        return b->value;
    if (b == keys.end())
        return keys.back().value;
    auto& a = *(b - 1);
    return mix(a.value, b->value, (t - a.time) / (b->time - a.time));
}
inline void animate(Scene& scene, float time) {
    for (auto& [id, n] : scene.nodes)
        if (!n.keys.empty() && !n.dynamic) {
            auto end = n.keys.back().time;
            n.position = sample(n.keys, n.loop && end > 0 ? std::fmod(time, end) : time);
        }
}
struct Pose {
    vec3 translation{};
    quat rotation{1, 0, 0, 0};
    vec3 scale{1};
};
inline Pose blend(Pose a, Pose b, float weight, bool additive = false) {
    if (additive) {
        b.translation += a.translation;
        b.rotation = a.rotation * b.rotation;
        b.scale *= a.scale;
    }
    return {mix(a.translation, b.translation, weight), slerp(a.rotation, b.rotation, weight),
            mix(a.scale, b.scale, weight)};
}
/// Parents must precede children. The root may be extracted for controller movement.
struct Skeleton {
    std::vector<int> parent;
    std::vector<mat4> inverseBind;
    std::vector<mat4> palette(const std::vector<Pose>& pose) const {
        if (pose.size() != parent.size() || pose.size() != inverseBind.size())
            return {};
        std::vector<mat4> out;
        for (size_t i = 0; i < pose.size(); ++i) {
            if (parent[i] >= int(i))
                return {};
            auto& p = pose[i];
            auto local = translate(mat4(1), p.translation) * mat4_cast(p.rotation) *
                         glm::scale(mat4(1), p.scale);
            out.push_back(parent[i] < 0 ? local : out[parent[i]] * local);
        }
        for (size_t i = 0; i < pose.size(); ++i)
            out[i] *= inverseBind[i];
        return out;
    }
};
} // namespace nx
