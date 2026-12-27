#pragma once
#include "platform/Studio.hpp"
#include "commands/History.hpp"
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>
#include <optional>
namespace nx {
namespace ui = ImGui;
inline const char* shapes[] = {"Empty", "Cube",   "Sphere", "Plane",
                               "glTF",  "Camera", "Light",  "Capsule"};
inline const char* marks[] = {"[ ]", "[B]", "[O]", "[=]", "[M]", "[C]", "[*]", "[I]"};
struct Editor {
    Studio& app;
    Scene& scene;
    ImGuiID editing{};
    History history;
    Scene clipboard;
    View view;
    std::set<Id> selected{3};
    Id active = 3;
    bool grid = true, local = false, snap = false, wire = false, settings = false, gameView = false,
         previous = false, dragging = false, marquee = false;
    float step = .25f, cursor = 0;
    ImVec2 start{};
    ImGuizmo::OPERATION op = ImGuizmo::TRANSLATE;
    std::string search, filter, query, command, shader, shaderText, sceneName = "Studio", component;
    fs::path folder = "assets";
    std::vector<fs::path> imports;
    explicit Editor(Studio& a);
    void frame(float dt);
    void top();
    void hierarchy();
    void inspector();
    void viewport(float dt);
    void content();
    struct Thumbnail {
        fs::file_time_type stamp{};
        std::vector<ImVec2> points;
        std::vector<ImU32> pixels, swatches;
    };
    std::map<std::string, Thumbnail> previews;
    void preview(const fs::path&);
    float times[150]{};
    int frameIndex{};
    void console();
    void tools();
    void create(int type);
    void select(Id id, bool multi = false) {
        if (!multi)
            selected.clear();
        if (id && scene.find(id) && !selected.erase(id))
            selected.insert(id);
        active = selected.contains(id) ? id : selected.empty() ? 0 : *selected.begin();
    }
    void checkpoint() { history.push(scene); }
    void restore(bool redo) {
        if (history.apply(scene, redo))
            select(active);
    }
    void copy();
    void paste();
    void remove();
    void save() { app.note(scene.save(app.file) ? "Saved " + app.file.string() : "Save failed"); }
    void open(const fs::path& path);
    void play() {
        app.play();
        gameView = true;
    }
    void stop() {
        app.game.reset();
        gameView = false;
    }
    void action(int key);
    void file(const fs::path&);
    void metadata(const fs::path&);
};
inline bool tab(const char* label, bool on) {
    if (on)
        ui::PushStyleColor(ImGuiCol_Button, ImVec4(.13, .36, .67, 1));
    bool pressed = ui::Button(label);
    if (on)
        ui::PopStyleColor();
    return pressed;
}
} // namespace nx
