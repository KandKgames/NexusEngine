#pragma once
#include "scene/Scene.hpp"
#include <deque>
namespace nx {
/// Snapshot commands coalesce continuous drags into one undo step.
struct History {
    std::deque<Scene> undo, redo;
    void push(const Scene& scene) {
        if (undo.size() == 80)
            undo.pop_front();
        undo.push_back(scene);
        redo.clear();
    }
    bool apply(Scene& scene, bool forward) {
        auto& src = forward ? redo : undo;
        auto& dst = forward ? undo : redo;
        if (src.empty())
            return false;
        dst.push_back(std::move(scene));
        scene = std::move(src.back());
        src.pop_back();
        return true;
    }
};
} // namespace nx
