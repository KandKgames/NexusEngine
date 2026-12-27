#include "scene/Scene.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
namespace nx {
using Json = nlohmann::json;
bool Scene::reparent(Id id, Id parent) {
    if (!find(id))
        return false;
    size_t depth = 0;
    for (Id p = parent; p; p = nodes.at(p).parent)
        if (++depth > nodes.size() || p == id || !find(p))
            return false;
    nodes.at(id).parent = parent;
    return true;
}
mat4 Scene::matrix(Id id) const {
    mat4 m(1);
    for (auto i = id; i; i = nodes.at(i).parent)
        m = nodes.at(i).local() * m;
    return m;
}
void Scene::erase(Id id) {
    if (!id)
        return;
    std::vector<Id> todo{id};
    while (!todo.empty()) {
        auto k = todo.back();
        todo.pop_back();
        for (auto& [i, n] : nodes)
            if (n.parent == k)
                todo.push_back(i);
        nodes.erase(k);
    }
}
Scene Scene::subtree(Id id) const {
    Scene out;
    out.next = next;
    for (auto& [i, n] : nodes) {
        for (Id k = i; k; k = nodes.at(k).parent)
            if (k == id) {
                out.nodes[i] = n;
                break;
            }
    }
    if (out.nodes.contains(id))
        out.nodes.at(id).parent = 0;
    return out;
}
Id Scene::insert(const Scene& source, Id root, Id parent) {
    auto copy = root ? source.subtree(root) : source;
    std::map<Id, Id> ids;
    for (auto& [i, n] : copy.nodes)
        ids[i] = next++;
    Id result = 0;
    for (auto& [i, n] : copy.nodes) {
        n.id = ids.at(i);
        if (!n.parent && !result)
            result = n.id;
        n.parent = n.parent ? ids.at(n.parent) : parent;
        nodes.emplace(n.id, std::move(n));
    }
    return result;
}
static Json encode(vec3 v) { return {v.x, v.y, v.z}; }
static vec3 decode(const Json& j) {
    return {j.at(0).get<float>(), j.at(1).get<float>(), j.at(2).get<float>()};
}
bool Scene::save(const fs::path& path) const {
    Json doc = {{"format", 1},
                {"environment", environment},
                {"cutoff", cutoff},
                {"reverb", reverb},
                {"gravity", gravity},
                {"exposure", exposure},
                {"master", master},
                {"cascades", cascades},
                {"ao", ao},
                {"bloom", bloom},
                {"fxaa", fxaa},
                {"shadows", shadows},
                {"nodes", Json::array()}};
    for (auto [id, n] : nodes) {
        Json j = {{"id", id}, {"parent", n.parent}, {"keys", Json::array()}};
        n.reflect([&](auto field, auto& value) {
            if constexpr (std::is_same_v<std::decay_t<decltype(value)>, vec3>)
                j[field] = encode(value);
            else
                j[field] = value;
        });
        for (auto k : n.keys)
            j["keys"].push_back({k.time, encode(k.value)});
        doc["nodes"].push_back(std::move(j));
    }
    std::ofstream out(path);
    out << doc.dump(2, ' ', false, Json::error_handler_t::replace);
    return bool(out.flush());
}
bool Scene::load(const fs::path& path) {
    try {
        std::ifstream in(path);
        Json doc;
        in >> doc;
        if (doc.at("format") != 1 || !doc.at("nodes").is_array())
            return false;
        Scene s;
        s.environment = doc.value("environment", "");
        s.cutoff = doc.value("cutoff", 20000.f);
        s.reverb = doc.value("reverb", 0.f);
        s.gravity = doc.value("gravity", s.gravity);
        s.exposure = doc.value("exposure", 1.f);
        s.master = doc.value("master", 1.f);
        s.cascades = doc.value("cascades", false);
        s.ao = doc.value("ao", true);
        s.fxaa = doc.value("fxaa", true);
        s.bloom = doc.value("bloom", true);
        s.shadows = doc.value("shadows", true);
        for (auto& j : doc.at("nodes")) {
            Node n;
            n.id = j.at("id").get<Id>();
            n.parent = j.value("parent", 0u);
            if (!n.id || n.id > 1000000000 || s.nodes.contains(n.id))
                return false;
            n.reflect([&](auto field, auto& value) {
                if (!j.contains(field))
                    return;
                if constexpr (std::is_same_v<std::decay_t<decltype(value)>, vec3>)
                    value = decode(j.at(field));
                else
                    j.at(field).get_to(value);
            });
            if (n.shape < 0 || n.shape > Capsule || any(lessThanEqual(n.scale, vec3(.0001f))))
                return false;
            if (j.contains("keys"))
                for (auto& k : j.at("keys"))
                    n.keys.push_back({k.at(0).get<float>(), decode(k.at(1))});
            std::ranges::sort(n.keys, {}, &Key::time);
            s.next = std::max(s.next, n.id + 1);
            s.nodes.emplace(n.id, std::move(n));
        }
        for (auto& [i, n] : s.nodes)
            if (!s.reparent(i, n.parent))
                return false;
        *this = std::move(s);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}
Scene Scene::sample() {
    Scene s;
    auto& floor = s.add(Plane, "Studio floor", {0, -.12f, 0}, {24, .2f, 24});
    floor.color = {.13f, .16f, .21f};
    floor.body = true;
    auto& plinth = s.add(Box, "Plinth", {0, .18f, 0}, {3.2f, .4f, 3.2f});
    plinth.color = {.24f, .3f, .4f};
    plinth.body = true;
    auto& hero = s.add(Box, "Rotor", {0, 1.65f, 0}, vec3(1.55f));
    hero.rotation = {25, 34, 14};
    hero.script = "Rotator";
    hero.metallic = .55f;
    hero.roughness = .24f;
    auto& ball = s.add(Sphere, "Copper", {2.5f, 1.8f, 0}, vec3(1.65f));
    ball.color = {1, .36f, .12f};
    ball.metallic = .75f;
    ball.dynamic = ball.body = true;
    auto& b = s.add(Sphere, "Porcelain", {-2.45f, .68f, .6f}, vec3(1.4f));
    b.color = {.82f, .9f, 1};
    auto& light = s.add(Sun, "Key light", {-4, 7, 3});
    light.color = {1, .92f, .8f};
    auto& camera = s.add(Camera, "Main camera", {6, 4.7f, 9});
    camera.rotation = {-19.35f, 33.69f, 0};
    return s;
}
} // namespace nx
