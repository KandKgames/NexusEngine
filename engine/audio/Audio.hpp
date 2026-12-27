#pragma once
#include "scene/Scene.hpp"
#include <memory>
namespace nx {
struct Audio {
    virtual ~Audio() = default;
    virtual void update(const Scene&, const View&) = 0;
    virtual void pause(bool) = 0;
    /// Render interleaved stereo frames with a device-free engine.
    virtual bool mix(float* out, unsigned frames) = 0;
    static std::unique_ptr<Audio> create(const Scene&, bool offline = false);
};
} // namespace nx
