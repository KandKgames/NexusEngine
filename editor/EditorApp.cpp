#include "Editor.hpp"
namespace nx {
Editor::Editor(Studio& a) : app(a), scene(a.scene) {
    auto& style = ui::GetStyle();
    ui::StyleColorsDark();
    style.WindowRounding = 4;
    style.FrameRounding = 4;
    style.GrabRounding = 4;
    style.TabRounding = 5;
    style.FramePadding = {7, 5};
    style.ItemSpacing = {6, 6};
    style.WindowPadding = {10, 10};
    style.WindowBorderSize = 0;
    auto c = style.Colors;
    c[ImGuiCol_WindowBg] = {.093, .108, .14, 1};
    c[ImGuiCol_MenuBarBg] = {.07, .08, .105, 1};
    c[ImGuiCol_FrameBg] = {.135, .156, .20, 1};
    c[ImGuiCol_Button] = {.16, .192, .25, 1};
    c[ImGuiCol_ButtonHovered] = {.2, .36, .58, 1};
    c[ImGuiCol_Header] = {.135, .208, .32, 1};
    c[ImGuiCol_Tab] = {.096, .112, .147, 1};
    c[ImGuiCol_TabSelected] = {.16, .20, .27, 1};
    c[ImGuiCol_HeaderHovered] = {.18, .32, .5, 1};
    c[ImGuiCol_CheckMark] = {.34, .73, 1, 1};
    c[ImGuiCol_TitleBgActive] = c[ImGuiCol_TitleBg] = {.07, .08, .105, 1};
    c[ImGuiCol_Text] = {.89, .92, .97, 1};
    c[ImGuiCol_TextDisabled] = {.54, .6, .7, 1};
    select(3);
    sceneName = app.file.stem().string();
    glfwSetWindowUserPointer(app.gpu.window, this);
    glfwSetDropCallback(app.gpu.window, [](GLFWwindow* window, int count, const char** paths) {
        auto self = static_cast<Editor*>(glfwGetWindowUserPointer(window));
        for (int i = 0; i < count; ++i)
            self->imports.push_back(
                fs::path(std::u8string(reinterpret_cast<const char8_t*>(paths[i]))));
    });
}
void Editor::create(int type) {
    checkpoint();
    auto& n = scene.add(type, shapes[type], {0, 1, 0});
    if (type == Plane)
        n.scale = {5, .08f, 5};
    if (type == Sun)
        n.position = {4, 6, 3};
    select(n.id);
}
void Editor::copy() {
    clipboard = {};
    for (auto id : selected) {
        bool child = false;
        for (auto p = scene.nodes.at(id).parent; p; p = scene.nodes.at(p).parent)
            child |= selected.contains(p);
        if (!child)
            clipboard.insert(scene, id);
    }
}
void Editor::paste() {
    if (clipboard.nodes.empty())
        return;
    checkpoint();
    auto id = scene.insert(clipboard);
    select(id);
    scene.nodes.at(id).position.x += .6f;
}
void Editor::remove() {
    if (selected.empty())
        return;
    checkpoint();
    for (auto id : selected)
        scene.erase(id);
    select(0);
}
void Editor::action(int key) {
    if (key == ImGuiKey_S)
        save();
    if (key == ImGuiKey_C)
        copy();
    if (key == ImGuiKey_D) {
        copy();
        paste();
    }
    if (key == ImGuiKey_V)
        paste();
    if (key == ImGuiKey_Z || key == ImGuiKey_Y)
        restore(key == ImGuiKey_Y);
}
void Editor::top() {
    if (ui::BeginMainMenuBar()) {
        ui::TextColored({.36, .74, 1, 1}, "  N E X U S  ");
        ui::Separator();
        ui::BeginDisabled(bool(app.game));
        if (ui::BeginMenu("File")) {
            if (ui::MenuItem("New scene")) {
                checkpoint();
                scene = {};
                select(0);
                sceneName = "Untitled";
                app.file = "assets/Untitled.scene";
            }
            if (ui::MenuItem("Save", "Ctrl+S"))
                save();
            if (ui::MenuItem("Save as / project settings"))
                settings = true;
            if (ui::MenuItem("Reload"))
                open(app.file);
            if (ui::MenuItem("Sample scene")) {
                checkpoint();
                scene = Scene::sample();
                select(3);
            }
            ui::EndMenu();
        }
        if (ui::BeginMenu("Edit")) {
            if (ui::MenuItem("Undo", "Ctrl+Z"))
                restore(false);
            if (ui::MenuItem("Redo", "Ctrl+Y"))
                restore(true);
            if (ui::MenuItem("Duplicate", "Ctrl+D")) {
                copy();
                paste();
            }
            if (ui::MenuItem("Delete", "Del"))
                remove();
            ui::EndMenu();
        }
        if (ui::BeginMenu("Create")) {
            for (int i = 0; i < 8; i++)
                if (ui::MenuItem(shapes[i]))
                    create(i);
            ui::EndMenu();
        }
        if (ui::MenuItem("Project"))
            settings = true;
        ui::EndDisabled();
        ui::SetCursorPosX(std::max(ui::GetCursorPosX() + 10, ui::GetWindowWidth() * .45f));
        if (tab("> Play", app.game && !app.game->paused) && !app.game)
            play();
        ui::BeginDisabled(!app.game);
        if (tab("II Pause", app.game && app.game->paused))
            app.game->pause();
        if (ui::Button("Stop"))
            stop();
        ui::EndDisabled();
        ui::SetCursorPosX(std::max(ui::GetCursorPosX() + 6, ui::GetWindowWidth() - 160));
        ui::TextDisabled("%s   %.0f fps", app.gpu.name(), ui::GetIO().Framerate);
        ui::EndMainMenuBar();
    }
}
void Editor::frame(float dt) {
    times[frameIndex] = dt * 1000;
    frameIndex = (frameIndex + 1) % 150;
    ImGuizmo::BeginFrame();
    top();
    if (previous != bool(app.game))
        gameView = bool(app.game);
    previous = bool(app.game);
    auto dock = ui::DockSpaceOverViewport(0, ui::GetMainViewport());
    auto* root = ui::DockBuilderGetNode(dock);
    if (root && !root->IsSplitNode() && root->Windows.empty()) {
        ui::DockBuilderSetNodeSize(dock, ui::GetMainViewport()->WorkSize);
        ImGuiID center = dock;
        auto right = ui::DockBuilderSplitNode(center, ImGuiDir_Right, .235f, nullptr, &center);
        auto left = ui::DockBuilderSplitNode(center, ImGuiDir_Left, .23f, nullptr, &center);
        auto bottom = ui::DockBuilderSplitNode(center, ImGuiDir_Down, .30f, nullptr, &center);
        ui::DockBuilderDockWindow("Hierarchy", left);
        ui::DockBuilderDockWindow("Inspector", right);
        ui::DockBuilderDockWindow("Viewport", center);
        ui::DockBuilderDockWindow("Performance", bottom);
        ui::DockBuilderDockWindow("Content", bottom);
        ui::DockBuilderDockWindow("Console", bottom);
        ui::DockBuilderDockWindow("Timeline", bottom);
        ui::DockBuilderFinish(dock);
    }
    auto& io = ui::GetIO();
    if (!io.WantTextInput) {
        if (ui::IsKeyPressed(ImGuiKey_F5, false)) {
            if (app.game)
                stop();
            else
                play();
        }
        if (!app.game) {
            if (io.KeyCtrl)
                for (auto key :
                     {ImGuiKey_Z, ImGuiKey_Y, ImGuiKey_D, ImGuiKey_V, ImGuiKey_C, ImGuiKey_S})
                    if (ui::IsKeyPressed(key, false))
                        action(key);
            if (ui::IsKeyPressed(ImGuiKey_Delete, false))
                remove();
        }
    }
    viewport(dt);
    hierarchy();
    inspector();
    if (ui::Begin("Performance")) {
        ui::Text("Frame time   %.2f ms     |     %zu models    |    %zu images", dt * 1000,
                 app.geometry.meshes.size(), app.geometry.images.size());
        ui::PlotLines("##history", times, 150, frameIndex, "Last 150 frames", 0, 50, {-1, 80});
        ui::Text("GPU buffers   %.1f MiB",
                 double(capacity + frameBytes + maxWidth * maxHeight * 4) / (1024 * 1024));
    }
    ui::End();
    tools();
    console();
    content();
}
} // namespace nx
int main(int argc, char** argv) {
    std::unique_ptr<nx::Editor> editor;
    return nx::run(argc, argv, true, [&](nx::Studio& app, float dt) {
        if (!editor)
            editor = std::make_unique<nx::Editor>(app);
        editor->frame(dt);
    });
}
