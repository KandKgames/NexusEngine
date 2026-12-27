#pragma once
#include "scene/Scene.hpp"
#include <memory>
namespace nx {
struct Geometry;
struct Contact {
    Id a, b;
    bool sensor;
};
struct Physics {
    std::vector<Contact> contacts;
    virtual ~Physics() = default;
    virtual void step(Scene&, float) = 0;
    virtual Id cast(vec3 start, vec3 delta, float radius = 0) = 0;
    static std::unique_ptr<Physics> create(Scene&, Geometry&);
};
} // namespace nx
