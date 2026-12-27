#pragma once
#include "scripting/Script.hpp"
#include "physics/Physics.hpp"
namespace nx {
struct Scripts {
    void* handle{};
    fs::path source, copy;
    fs::file_time_type stamp{};
    std::map<std::string, Entry> registry;
    std::map<Id, std::pair<Entry, ScriptComponent*>> live;
    Scene* scene{};
    Physics* physics{};
    float time{};
    vec2 movement{};
    bool jump{};
    std::string message;
    explicit Scripts(fs::path module) : source(std::move(module)) {}
    Scripts(const Scripts&) = delete;
    bool reload(bool force = false);
    void start(Scene&, Physics&);
    void update(float dt, bool fixed);
    void contacts();
    void stop();
    ~Scripts();
};
} // namespace nx
