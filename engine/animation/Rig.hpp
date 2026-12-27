#pragma once
#include "animation/Animator.hpp"
#include <cgltf.h>
namespace nx {
struct Channel {
    int node;
    cgltf_animation_path_type type;
    bool step;
    std::vector<float> times;
    std::vector<vec4> values;
    void apply(Pose& p, float t) const;
};
struct Clip {
    std::string name;
    float end{};
    std::vector<Channel> channels;
};
struct Rig {
    std::vector<Pose> rest;
    std::vector<mat4> local;
    std::vector<int> parent, joints;
    std::vector<mat4> inverseBind;
    std::vector<Clip> clips;
    void load(cgltf_data&);
    std::vector<mat4> evaluate(float t, int state, int layer, float weight, bool additive,
                               bool rootMotion, vec3& displacement) const;
};
} // namespace nx
