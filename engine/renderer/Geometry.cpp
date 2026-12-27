#include "renderer/Geometry.hpp"
#include <cgltf.h>
#include <stb_image.h>
#include <glm/gtc/type_ptr.hpp>
namespace nx {
namespace {
void build(Packet& out, Triangle* t, size_t n) {
    auto index = out.size();
    vec3 low(1e30f), high(-1e30f);
    for (size_t i = 0; i < n; ++i) {
        auto& a = t[i];
        low = min(low, min(a.a, min(a.b, a.c)));
        high = max(high, max(a.a, max(a.b, a.c)));
    }
    out.emplace_back(low - .0001f, 0);
    out.emplace_back(high + .0001f, n <= 4 ? n : 0);
    if (n <= 4) {
        for (size_t i = 0; i < n; i++)
            for (int j = 0; j < 3; j++)
                out.emplace_back(j == 0 ? t[i].a : j == 1 ? t[i].b : t[i].c, t[i].influence[j]);
    } else {
        vec3 dim = high - low;
        int axis = dim.x > dim.y ? 0 : 1;
        if (dim.z > dim[axis])
            axis = 2;
        auto mid = n / 2;
        std::nth_element(t, t + mid, t + n, [axis](auto& a, auto& b) {
            return (a.a + a.b + a.c)[axis] < (b.a + b.b + b.c)[axis];
        });
        build(out, t, mid);
        build(out, t + mid, n - mid);
    }
    out[index].w = float(out.size());
}
} // namespace
Mesh& Geometry::load(const std::string& path) {
    auto& m = meshes[path];
    std::error_code ec;
    auto stamp = fs::last_write_time(path, ec);
    if (m.stamp == stamp)
        return m;
    m = {};
    m.stamp = stamp;
    cgltf_options opts{};
    cgltf_data* data = nullptr;
    auto failed = [&]() -> Mesh& {
        error = "Cannot import " + path;
        return m;
    };
    if (ec || cgltf_parse_file(&opts, path.c_str(), &data) != cgltf_result_success)
        return failed();
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> hold(data, cgltf_free);
    if (cgltf_load_buffers(&opts, data, path.c_str()) != cgltf_result_success ||
        cgltf_validate(data) != cgltf_result_success)
        return failed();
    if (data->skins_count)
        m.rig.load(*data);
    for (size_t j = 0; j < data->nodes_count; ++j) {
        auto& node = data->nodes[j];
        if (!node.mesh)
            continue;
        auto base = m.rig.joints.size();
        if (node.skin)
            for (size_t j = 0; j < node.skin->joints_count; ++j) {
                m.rig.joints.push_back(int(cgltf_node_index(data, node.skin->joints[j])));
                mat4 bind(1);
                if (node.skin->inverse_bind_matrices)
                    cgltf_accessor_read_float(node.skin->inverse_bind_matrices, j, value_ptr(bind),
                                              16);
                m.rig.inverseBind.push_back(bind);
            }
        mat4 world(1);
        cgltf_node_transform_world(&node, value_ptr(world));
        for (size_t i = 0; i < node.mesh->primitives_count; ++i) {
            auto& p = node.mesh->primitives[i];
            if (p.type != cgltf_primitive_type_triangles)
                continue;
            auto pos = cgltf_find_accessor(&p, cgltf_attribute_type_position, 0);
            if (!pos)
                continue;
            auto count = p.indices ? p.indices->count : pos->count;
            if (m.triangles.size() + count / 3 > 400000) {
                m.triangles.clear();
                return failed();
            }
            auto vertex = [&](size_t k) {
                vec3 v{};
                cgltf_accessor_read_float(
                    pos, p.indices ? cgltf_accessor_read_index(p.indices, k) : k, value_ptr(v), 3);
                return vec3(world * vec4(v, 1));
            };
            auto joints = cgltf_find_accessor(&p, cgltf_attribute_type_joints, 0),
                 weights = cgltf_find_accessor(&p, cgltf_attribute_type_weights, 0);
            std::map<size_t, unsigned> lookup;
            for (size_t k = 0; k + 2 < count; k += 3) {
                Triangle tri{vertex(k), vertex(k + 1), vertex(k + 2)};
                if (joints && weights && node.skin && node.skin->joints_count) {
                    for (int j = 0; j < 3; j++) {
                        auto idx = p.indices ? cgltf_accessor_read_index(p.indices, k + j) : k + j;
                        if (!lookup.contains(idx)) {
                            Influence v{};
                            cgltf_accessor_read_float(pos, idx, value_ptr(v.bind), 3);
                            cgltf_accessor_read_float(joints, idx, value_ptr(v.joints), 4);
                            cgltf_accessor_read_float(weights, idx, value_ptr(v.weights), 4);
                            v.joints =
                                clamp(v.joints, vec4(0), vec4(float(node.skin->joints_count - 1))) +
                                float(base);
                            float sum = dot(v.weights, vec4(1));
                            v.weights = sum > 0 ? v.weights / sum : vec4(1, 0, 0, 0);
                            m.influences.push_back(v);
                            lookup[idx] = unsigned(m.influences.size());
                        }
                        tri.influence[j] = lookup.at(idx);
                    }
                }
                m.triangles.push_back(tri);
            }
        }
    }
    if (m.triangles.empty())
        return failed();
    build(m.tree, m.triangles.data(), m.triangles.size());
    error.clear();
    return m;
}
size_t Geometry::image(Packet& packet, const std::string& path) {
    if (path.empty())
        return 0;
    auto& asset = images[path];
    std::error_code ec;
    auto stamp = fs::last_write_time(path, ec);
    if (asset.stamp != stamp) {
        asset = {};
        asset.stamp = stamp;
        int w = 0, h = 0, channels = 0;
        if (ec || !stbi_info(path.c_str(), &w, &h, &channels) || w <= 0 || h <= 0 ||
            int64_t(w) * h > 16777216) {
            error = "Cannot decode " + path;
            return 0;
        }
        auto pixels = stbi_load(path.c_str(), &w, &h, &channels, 3);
        if (!pixels)
            return 0;
        int stride = std::max(1, (std::max(w, h) + 1023) / 1024);
        int width = (w + stride - 1) / stride, height = (h + stride - 1) / stride;
        asset.tree.resize(1 + (width * height + 3) / 4);
        asset.tree[0] = vec4(width, height, 0, 0);
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                int index = y * width + x;
                auto p = pixels + 3 * (y * stride * w + x * stride);
                asset.tree[1 + index / 4][index % 4] = float(p[0] + 256 * p[1] + 65536 * p[2]);
            }
        stbi_image_free(pixels);
    }
    if (asset.tree.empty() || (packet.size() + asset.tree.size()) * 16 > capacity)
        return 0;
    size_t result = packet.size();
    packet.insert(packet.end(), asset.tree.begin(), asset.tree.end());
    return result;
}
Packet Geometry::pack(const Scene& scene, const View& cam, int w, int h,
                      const std::set<Id>& selected, bool grid) {
    Packet data(10);
    auto inverseView = inverse(cam.view());
    auto proj = cam.project(float(w) / h);
    data[0] = vec4(cam.eye, 0);
    data[1] = inverseView[0] / proj[0][0];
    data[2] = inverseView[1] / proj[1][1];
    data[3] = vec4(-vec3(inverseView[2]), cam.ortho ? 1 : 0);
    data[4] = vec4(-4, 7, 3, scene.shadows ? (scene.cascades ? 2 : 1) : 0);
    data[5] = vec4(1, 1, 1, scene.exposure);
    data[6] = vec4(scene.ao, scene.bloom, scene.fxaa, grid);
    data[7] = vec4(w, h, 0, 0);
    std::map<std::string, std::vector<size_t>> ranges;
    std::map<size_t, const Node*> owners;
    triangles = 0;
    for (auto& [id, n] : scene.nodes) {
        if (!n.visible || n.shape == Empty || n.shape == Camera)
            continue;
        if (n.shape == Sun) {
            data[4] = vec4(vec3(scene.matrix(id)[3]) + vec3(.0001f),
                           scene.shadows ? (scene.cascades ? 2 : 1) : 0);
            data[5] = vec4(n.color, scene.exposure);
            continue;
        }
        if (data[0].w >= 2048) {
            error = "Instance limit reached";
            break;
        }
        auto transform = scene.matrix(id);
        bool outside = false;
        if (n.shape != Model) {
            auto clip = proj * cam.view() * transform;
            for (int axis = 0; axis < 3; ++axis)
                for (float sign : {-1.f, 1.f}) {
                    vec4 plane{};
                    for (int i = 0; i < 4; i++)
                        plane[i] = clip[i].w + sign * clip[i][axis];
                    if (plane.w + .5f * (abs(plane.x) + abs(plane.y) + abs(plane.z)) < 0)
                        outside = true;
                }
            if (outside && !scene.shadows)
                continue;
        }
        auto inv = inverse(transform);
        for (int j = 0; j < 4; ++j)
            data.push_back(inv[j]);
        data.emplace_back(n.color, n.roughness);
        owners[data.size()] = &n;
        if (n.shape == Model) {
            bool low = !n.lodAsset.empty() && length(cam.eye - vec3(transform[3])) > n.lodDistance;
            ranges[low ? n.lodAsset : n.asset].push_back(data.size());
        }
        data.emplace_back(n.shape, 0, 0, n.metallic);
        data.emplace_back(n.emission, selected.contains(id), 0, outside ? 1 : 0);
        data[0].w++;
    }
    std::map<std::string, size_t> textures;
    data[8].x = image(data, scene.environment);
    for (auto [k, node] : owners)
        if (!node->texture.empty()) {
            if (!textures.contains(node->texture))
                textures[node->texture] = image(data, node->texture);
            data[k + 1].z = textures[node->texture];
        }
    for (auto& [path, list] : ranges) {
        auto& mesh = load(path);
        if ((data.size() + mesh.tree.size()) * 16 > capacity) {
            error = "Mesh buffer full";
            continue;
        }
        if (!mesh.influences.empty()) {
            for (auto k : list) {
                auto& n = *owners.at(k);
                vec3 root;
                auto matrices = mesh.rig.evaluate(elapsed * n.speed, n.clip, n.layer, n.mixWeight,
                                                  n.additive, n.rootMotion, root);
                if ((data.size() + mesh.tree.size() + matrices.size() * 4 +
                     mesh.influences.size() * 3) *
                        16 >
                    capacity) {
                    error = "Skin buffer full";
                    break;
                }
                auto palette = data.size();
                for (auto& matrix : matrices)
                    for (int c = 0; c < 4; c++)
                        data.push_back(matrix[c]);
                auto weights = data.size();
                std::vector<vec3> positions;
                for (auto& v : mesh.influences) {
                    data.emplace_back(v.bind, 1);
                    data.push_back(v.joints * 4.f + float(palette));
                    data.push_back(v.weights);
                    vec4 p(0);
                    for (int c = 0; c < 4; c++)
                        p += matrices[size_t(v.joints[c])] * vec4(v.bind, 1) * v.weights[c];
                    positions.push_back(vec3(p));
                }
                auto start = data.size();
                data.insert(data.end(), mesh.tree.begin(), mesh.tree.end());
                // Refit bounds for the current pose while retaining the original BVH topology.
                auto refit = [&](auto&& self, size_t index) -> size_t {
                    size_t end = start + size_t(data[index].w);
                    data[index].w = end;
                    vec3 lo(1e30f), hi(-1e30f);
                    auto include = [&](vec3 p) {
                        lo = min(lo, p);
                        hi = max(hi, p);
                    };
                    if (data[index + 1].w) {
                        for (size_t j = index + 2; j < end; ++j) {
                            if (data[j].w > 0) {
                                auto i = size_t(data[j].w) - 1;
                                include(positions[i]);
                                data[j].w = weights + i * 3;
                            } else
                                include(data[j]);
                        }
                    } else
                        for (size_t j = index + 2; j < end;) {
                            auto next = self(self, j);
                            include(data[j]);
                            include(data[j + 1]);
                            j = next;
                        }
                    data[index] = vec4(lo - .0001f, data[index].w);
                    data[index + 1] = vec4(hi + .0001f, data[index + 1].w);
                    return end;
                };
                refit(refit, start);
                data[k].y = start;
                data[k].z = data.size();
                data[k - 2] -= vec4(root, 0);
                triangles += mesh.triangles.size();
            }
            continue;
        }
        auto start = data.size();
        data.insert(data.end(), mesh.tree.begin(), mesh.tree.end());
        for (auto i = start; i < data.size();) {
            data[i].w += start;
            i += 2 + 3 * int(data[i + 1].w);
        }
        for (auto k : list) {
            data[k].y = start;
            data[k].z = data.size();
        }
        triangles += mesh.triangles.size() * list.size();
    }
    return data;
}
Id Geometry::pick(const Scene& scene, const View& cam, float aspect, vec2 ndc) {
    auto inv = inverse(cam.project(aspect) * cam.view());
    auto a = inv * vec4(ndc, -1, 1), b = inv * vec4(ndc, 1, 1);
    a /= a.w;
    b /= b.w;
    vec4 dir = vec4(normalize(vec3(b - a)), 0);
    float best = 500;
    Id hit = 0;
    for (auto& [id, n] : scene.nodes) {
        if (!n.visible || n.shape == Empty || n.shape == Camera || n.shape == Sun)
            continue;
        auto m = inverse(scene.matrix(id));
        vec3 p = m * a, v = m * dir;
        float t = 1e20f;
        if (n.shape == Model) {
            for (auto& tri : load(n.asset).triangles) {
                auto e = tri.b - tri.a, f = tri.c - tri.a, q = cross(v, f), s = p - tri.a;
                float det = dot(e, q);
                if (abs(det) < 1e-8f)
                    continue;
                float u = dot(s, q) / det, w = dot(v, cross(s, e)) / det,
                      d = dot(f, cross(s, e)) / det;
                if (u >= 0 && w >= 0 && u + w <= 1 && d > 0)
                    t = min(t, d);
            }
        } else if (n.shape == Sphere) {
            float h = dot(p, v) * dot(p, v) - dot(v, v) * (dot(p, p) - .25f);
            if (h >= 0)
                t = (-dot(p, v) - sqrt(h)) / dot(v, v);
        } else {
            auto l = (-.5f - p) / v, r = (.5f - p) / v, lo = min(l, r), hi = max(l, r);
            float nearT = max(lo.x, max(lo.y, lo.z));
            if (nearT <= min(hi.x, min(hi.y, hi.z)))
                t = nearT;
        }
        if (t > 0 && t < best) {
            best = t;
            hit = id;
        }
    }
    return hit;
}
} // namespace nx
