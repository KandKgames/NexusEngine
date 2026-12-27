#pragma once
#include "scene/Simulation.hpp"
#include <functional>
namespace nx {
struct Studio {
    Device& gpu;
    Scripts scripts;
    Scene scene;
    Geometry geometry;
    Input input;
    std::unique_ptr<Simulation> game;
    fs::path file = "assets/Studio.scene";
    std::vector<std::string> log;
    fs::file_time_type shaderStamp{};
    double lastCheck = -1;
    bool test{};
    Studio(Device&, const fs::path& module, bool smoke);
    void play() {
        if (!game)
            game = std::make_unique<Simulation>(scene, geometry, scripts);
    }
    void note(std::string msg);
    void watch();
    ImTextureID render(const Scene&, const View&, ImVec2 size, const std::set<Id>& selection = {},
                       bool grid = false);
    ImVec2 uv{};
};
using Frame = std::function<void(Studio&, float)>;
int run(int argc, char** argv, bool editor, Frame frame, bool standalone = false);
} // namespace nx
