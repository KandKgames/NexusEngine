#pragma once
#include <glm/glm.hpp>
#include <cstdint>
namespace nx {
/// C++ plugin ABI. Use the same compiler, build type and GLM flags as the host.
/// Allocation and destruction remain inside the module.
struct Context {
    unsigned entity;
    glm::vec3 *position, *rotation, *velocity, *color;
    float speed, time;
    glm::vec2 movement;
    bool jump;
    void* host;
    unsigned (*cast)(void*, glm::vec3, glm::vec3, float);
    void (*spawn)(void*, glm::vec3);
    bool (*lookup)(void*, const char*, glm::vec3*);
    bool (*exists)(const char*);
};
struct ScriptComponent {
    Context api{};
    virtual ~ScriptComponent() = default;
    virtual void OnCreate() {}
    virtual void OnStart() {}
    virtual void OnUpdate(float) {}
    virtual void OnFixedUpdate(float) {}
    virtual void OnDestroy() {}
    virtual void OnCollisionEnter(unsigned) {}
    virtual void OnTriggerEnter(unsigned) {}
};
struct Entry {
    const char* name;
    ScriptComponent* (*make)();
    void (*destroy)(ScriptComponent*);
};
struct Module {
    unsigned abi, count;
    const Entry* entries;
};
constexpr unsigned scriptABI = 0x10000 + sizeof(Context);
#define NEXUS_SCRIPT(T)                                                                            \
    {#T, +[]() -> nx::ScriptComponent* { return new T; },                                          \
     +[](nx::ScriptComponent* p) { delete static_cast<T*>(p); }}
#ifdef _WIN32
#define NEXUS_EXPORT extern "C" __declspec(dllexport)
#else
#define NEXUS_EXPORT extern "C" __attribute__((visibility("default")))
#endif
#define NEXUS_MODULE(...)                                                                          \
    NEXUS_EXPORT nx::Module nexusModule() {                                                        \
        static const nx::Entry entries[] = {__VA_ARGS__};                                          \
        return {nx::scriptABI, sizeof(entries) / sizeof(entries[0]), entries};                     \
    }
} // namespace nx
