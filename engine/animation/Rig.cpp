#include "animation/Rig.hpp"
#include <glm/gtc/type_ptr.hpp>
namespace nx {
void Channel::apply(Pose& p, float t) const {
    auto next = std::upper_bound(times.begin(), times.end(), t) - times.begin();
    size_t i = next ? next - 1 : 0, j = std::min(size_t(next), times.size() - 1);
    float w = i == j || step ? 0 : clamp((t - times[i]) / (times[j] - times[i]), 0.f, 1.f);
    auto q = [](vec4 a) { return quat(a.w, a.x, a.y, a.z); };
    if (type == cgltf_animation_path_type_rotation)
        p.rotation = normalize(slerp(q(values[i]), q(values[j]), w));
    else if (type == cgltf_animation_path_type_translation)
        p.translation = mix(values[i], values[j], w);
    else if (type == cgltf_animation_path_type_scale)
        p.scale = mix(values[i], values[j], w);
}
void Rig::load(cgltf_data& data) {
    for (size_t i = 0; i < data.nodes_count; i++) {
        auto& n = data.nodes[i];
        parent.push_back(n.parent ? int(cgltf_node_index(&data, n.parent)) : -1);
        Pose p;
        if (n.has_rotation)
            p.rotation = make_quat(n.rotation);
        if (n.has_scale)
            p.scale = make_vec3(n.scale);
        if (n.has_translation)
            p.translation = make_vec3(n.translation);
        rest.push_back(p);
        local.push_back(n.has_matrix ? make_mat4(n.matrix) : mat4(1));
    }
    for (size_t i = 0; i < data.animations_count; ++i) {
        auto& source = data.animations[i];
        Clip clip;
        clip.name = source.name ? source.name : std::to_string(i);
        for (size_t k = 0; k < source.channels_count; ++k) {
            auto& input = source.channels[k];
            auto& sampler = *input.sampler;
            if (!input.target_node || !sampler.input->count ||
                input.target_path == cgltf_animation_path_type_weights)
                continue;
            Channel channel{int(cgltf_node_index(&data, input.target_node)), input.target_path,
                            sampler.interpolation == cgltf_interpolation_type_step};
            for (size_t f = 0; f < sampler.input->count; ++f) {
                float time{};
                vec4 v{};
                cgltf_accessor_read_float(sampler.input, f, &time, 1);
                auto frame =
                    sampler.interpolation == cgltf_interpolation_type_cubic_spline ? 3 * f + 1 : f;
                cgltf_accessor_read_float(sampler.output, frame, value_ptr(v), 4);
                channel.times.push_back(time);
                channel.values.push_back(v);
                clip.end = max(time, clip.end);
            }
            clip.channels.push_back(std::move(channel));
        }
        clips.push_back(std::move(clip));
    }
}
std::vector<mat4> Rig::evaluate(float t, int state, int layer, float weight, bool additive,
                                bool rootMotion, vec3& displacement) const {
    auto poseAt = [&](int index) {
        auto pose = rest;
        if (index >= 0 && size_t(index) < clips.size()) {
            auto& clip = clips[index];
            float time = clip.end > 0 ? std::fmod(t, clip.end) : 0;
            for (auto& channel : clip.channels)
                channel.apply(pose[channel.node], time);
        }
        return pose;
    };
    auto pose = poseAt(state);
    if (weight > 0 && layer >= 0 && size_t(layer) < clips.size()) {
        auto other = poseAt(layer);
        for (size_t i = 0; i < pose.size(); ++i) {
            if (additive) {
                other[i].translation -= rest[i].translation;
                other[i].rotation = inverse(rest[i].rotation) * other[i].rotation;
                other[i].scale /= max(rest[i].scale, vec3(.0001f));
            }
            pose[i] = blend(pose[i], other[i], weight, additive);
        }
    }
    displacement = {};
    if (rootMotion && !joints.empty()) {
        int root = joints[0];
        displacement = pose[root].translation - rest[root].translation;
        pose[root].translation = rest[root].translation;
    }
    std::vector<mat4> world(pose.size());
    std::vector<bool> built(pose.size());
    auto resolve = [&](auto&& self, int i) -> mat4 {
        if (built[i])
            return world[i];
        built[i] = true;
        auto& p = pose[i];
        return world[i] = (parent[i] >= 0 ? self(self, parent[i]) : mat4(1)) * local[i] *
                          translate(mat4(1), p.translation) * mat4_cast(p.rotation) *
                          glm::scale(mat4(1), p.scale);
    };
    std::vector<mat4> result;
    result.reserve(joints.size());
    for (size_t i = 0; i < joints.size(); ++i)
        result.push_back(resolve(resolve, joints[i]) * inverseBind[i]);
    return result;
}
} // namespace nx
