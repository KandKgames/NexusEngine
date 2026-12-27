#include "scripting/Scripts.hpp"
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
namespace nx {
namespace {
void unload(void* handle, const fs::path& path) {
    if (!handle)
        return;
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(handle));
#else
    dlclose(handle);
#endif
    std::error_code ec;
    fs::remove(path, ec);
}
} // namespace
bool Scripts::reload(bool force) {
    std::error_code ec;
    auto modified = fs::last_write_time(source, ec);
    if (ec) {
        message = "Script library missing";
        return false;
    }
    if (!force && modified == stamp)
        return false;
    auto next = source.parent_path() /
                ("nexus-live-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
                 source.extension().string());
    if (!fs::copy_file(source, next, ec)) {
        message = "Cannot stage script library";
        return false;
    }
    using Query = Module (*)();
#ifdef _WIN32
    auto lib = LoadLibraryW(next.c_str());
    auto query = lib ? reinterpret_cast<Query>(GetProcAddress(lib, "nexusModule")) : nullptr;
#else
    auto lib = dlopen(next.c_str(), RTLD_NOW | RTLD_LOCAL);
    auto query = lib ? reinterpret_cast<Query>(dlsym(lib, "nexusModule")) : nullptr;
#endif
    auto mod = query ? query() : Module{};
    std::map<std::string, Entry> candidate;
    if (mod.abi == scriptABI && mod.count <= 512 && mod.entries)
        for (unsigned i = 0; i < mod.count; ++i) {
            auto e = mod.entries[i];
            if (e.name && e.make && e.destroy)
                candidate.emplace(e.name, e);
        }
    if (candidate.empty() || candidate.size() != mod.count) {
        unload(lib, next);
        if (!lib)
            fs::remove(next, ec);
        message = "Invalid script module, previous version retained";
        return false;
    }
    auto* s = scene;
    auto* p = physics;
    auto elapsed = time;
    stop();
    unload(handle, copy);
    handle = lib;
    copy = next;
    stamp = modified;
    registry = std::move(candidate);
    if (s && p) {
        start(*s, *p);
        time = elapsed;
    }
    message = "Loaded " + std::to_string(registry.size()) + " scripts";
    return true;
}
void Scripts::start(Scene& s, Physics& p) {
    stop();
    scene = &s;
    physics = &p;
    time = 0;
    for (auto& [id, n] : s.nodes)
        if (registry.contains(n.script)) {
            auto entry = registry.at(n.script);
            auto instance = entry.make();
            live[id] = {entry, instance};
            instance->api = {id,
                             &n.position,
                             &n.rotation,
                             &n.velocity,
                             &n.color,
                             n.speed,
                             0,
                             {},
                             false,
                             this,
                             [](void* host, vec3 a, vec3 b, float r) {
                                 return static_cast<Scripts*>(host)->physics->cast(a, b, r);
                             },
                             [](void* host, vec3 at) {
                                 auto& scene = *static_cast<Scripts*>(host)->scene;
                                 if (scene.nodes.size() < 512) {
                                     auto& ball = scene.add(Sphere, "Spawned", at, vec3(.6f));
                                     ball.dynamic = ball.body = true;
                                 }
                             },
                             [](void* host, const char* name, vec3* out) {
                                 for (auto& [id, n] : static_cast<Scripts*>(host)->scene->nodes)
                                     if (n.name == name) {
                                         *out = n.position;
                                         return true;
                                     }
                                 return false;
                             },
                             [](const char* path) {
                                 std::error_code ec;
                                 return fs::is_regular_file(path, ec);
                             }};
            instance->OnCreate();
        }
    for (auto& [id, item] : live)
        item.second->OnStart();
}
void Scripts::update(float dt, bool fixed) {
    if (!fixed)
        time += dt;
    for (auto& [id, item] : live) {
        auto p = item.second;
        p->api.time = time;
        p->api.movement = movement;
        p->api.jump = jump;
        if (fixed)
            p->OnFixedUpdate(dt);
        else
            p->OnUpdate(dt);
    }
}
void Scripts::contacts() {
    for (auto e : physics->contacts)
        for (auto id : {e.a, e.b})
            if (live.contains(id)) {
                auto p = live.at(id).second;
                auto other = id == e.a ? e.b : e.a;
                if (e.sensor)
                    p->OnTriggerEnter(other);
                else
                    p->OnCollisionEnter(other);
            }
}
void Scripts::stop() {
    for (auto& [id, item] : live) {
        item.second->OnDestroy();
        item.first.destroy(item.second);
    }
    live.clear();
    scene = nullptr;
    physics = nullptr;
}
Scripts::~Scripts() {
    stop();
    unload(handle, copy);
}
} // namespace nx
