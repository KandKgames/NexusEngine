#include "Editor.hpp"
#include <random>
#include <sstream>
namespace nx {
void Editor::metadata(const fs::path& path) {
    auto meta = path.string() + ".meta";
    if (app.test || fs::exists(meta))
        return;
    std::random_device random;
    std::ofstream out(meta);
    out << "{\"guid\":\"" << std::hex << std::setfill('0');
    for (int i = 0; i < 4; i++)
        out << std::setw(8) << random();
    out << "\"}\n";
}
void Editor::open(const fs::path& path) {
    Scene next;
    if (!next.load(path)) {
        app.note("Error: invalid scene");
        return;
    }
    checkpoint();
    scene = std::move(next);
    app.file = path;
    sceneName = path.stem().string();
    select(0);
    app.note("Opened " + path.string());
}
void Editor::file(const fs::path& path) {
    auto ext = path.extension();
    if (fs::is_directory(path)) {
        folder = path;
        return;
    }
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg") {
        checkpoint();
        if (auto n = scene.find(active))
            n->texture = path.generic_string();
        else
            scene.environment = path.generic_string();
    } else if (ext == ".scene")
        open(path);
    else if (ext == ".prefab") {
        Scene prefab;
        if (!prefab.load(path))
            return;
        checkpoint();
        select(scene.insert(prefab));
        if (auto n = scene.find(active))
            n->prefab = path.generic_string();
    } else if (ext == ".gltf" || ext == ".glb") {
        auto& m = app.geometry.load(path.string());
        if (m.triangles.empty()) {
            app.note(app.geometry.error);
            return;
        }
        create(Model);
        auto& n = scene.nodes.at(active);
        n.name = path.stem().string();
        n.asset = path.generic_string();
        n.position = {};
    } else if (ext == ".comp") {
        shader = path.generic_string();
        shaderText = read(path);
    } else if (ext == ".wav" || ext == ".mp3" || ext == ".flac") {
        if (!scene.find(active))
            create(Empty);
        checkpoint();
        scene.nodes.at(active).sound = path.generic_string();
    } else if (ext == ".mat" && scene.find(active)) {
        Scene mat;
        if (!mat.load(path) || mat.nodes.empty())
            return;
        checkpoint();
        auto& source = mat.nodes.begin()->second;
        for (auto id : selected) {
            auto& n = scene.nodes.at(id);
            n.texture = source.texture;
            n.color = source.color;
            n.roughness = source.roughness;
            n.metallic = source.metallic;
            n.emission = source.emission;
        }
    }
}
void Editor::content() {
    std::error_code ec;
    for (auto& path : imports) {
        auto dest = folder / path.filename();
        if (fs::copy_file(path, dest, fs::copy_options::none, ec)) {
            metadata(dest);
            app.note("Imported " + dest.string());
        } else
            app.note("Import skipped: " + ec.message());
    }
    imports.clear();
    if (ui::Begin("Content")) {
        ui::BeginDisabled(bool(app.game));
        if (ui::Button("Up") && folder != "assets")
            folder = folder.parent_path();
        ui::SameLine();
        ui::TextUnformatted(folder.generic_string().c_str());
        ui::SameLine();
        ui::SetNextItemWidth(150);
        ui::InputTextWithHint("##filter", "Name or type", &filter);
        ui::SameLine();
        if (ui::Button("Save .mat") && scene.find(active)) {
            Scene m;
            auto& n = m.add(Box, "Material");
            auto& a = scene.nodes.at(active);
            n.texture = a.texture;
            n.color = a.color;
            n.roughness = a.roughness;
            n.metallic = a.metallic;
            n.emission = a.emission;
            m.save(folder / ("Material-" + std::to_string(active) + ".mat"));
        }
        ui::Separator();
        std::vector<fs::path> paths;
        for (auto& e : fs::directory_iterator(folder, ec))
            if (e.path().extension() != ".meta" && e.path().extension() != ".spv" &&
                e.path().filename().string().find(filter) != std::string::npos)
                paths.push_back(e.path());
        std::ranges::sort(paths);
        int columns = std::max(1, int(ui::GetContentRegionAvail().x / 106));
        if (ui::BeginTable("Files", columns)) {
            for (auto& path : paths) {
                auto name = path.filename().string(), full = path.generic_string();
                bool dir = fs::is_directory(path, ec);
                if (!dir)
                    metadata(path);
                ui::TableNextColumn();
                ui::PushID(full.c_str());
                auto ext = dir ? "DIR" : path.extension().string();
                auto color = dir               ? ImVec4(.4, .3, .13, 1)
                             : ext == ".scene" ? ImVec4(.16, .29, .51, 1)
                             : ext == ".comp"  ? ImVec4(.28, .2, .44, 1)
                                               : ImVec4(.10, .31, .32, 1);
                ui::PushStyleColor(ImGuiCol_Button, color);
                bool drawPreview = ext == ".gltf" || ext == ".glb" || ext == ".scene" ||
                                   ext == ".mat" || ext == ".prefab" || ext == ".jpg" ||
                                   ext == ".jpeg" || ext == ".png";
                ui::Button(((drawPreview ? std::string{} : ext) + "##asset").c_str(), {-1, 44});
                if (drawPreview && ui::IsItemVisible())
                    preview(path);
                ui::PopStyleColor();
                if (ui::IsItemHovered()) {
                    ui::SetTooltip("%s\nDouble-click to open", full.c_str());
                    if (ui::IsMouseDoubleClicked(0))
                        file(path);
                }
                if (!dir && ui::BeginDragDropSource()) {
                    ui::SetDragDropPayload("ASSET", full.c_str(), full.size() + 1);
                    ui::TextUnformatted(name.c_str());
                    ui::EndDragDropSource();
                }
                if (ui::BeginPopupContextItem()) {
                    if (ui::MenuItem("Open"))
                        file(path);
                    if (ext == ".prefab" && ui::MenuItem("Edit as scene"))
                        open(path);
                    if (ext == ".scene" && ui::MenuItem("Set as startup"))
                        std::ofstream("assets/startup.txt") << full;
                    ui::EndPopup();
                }
                ui::TextUnformatted(name.c_str());
                ui::PopID();
            }
            ui::EndTable();
        }
        ui::EndDisabled();
    }
    ui::End();
}
void Editor::console() {
    if (ui::Begin("Console")) {
        if (ui::Button("Clear"))
            app.log.clear();
        ui::SameLine();
        if (ui::Button("Export")) {
            std::ofstream out("Editor.log");
            for (auto& line : app.log)
                out << line << '\n';
        }
        ui::SameLine();
        ui::SetNextItemWidth(-1);
        ui::InputTextWithHint("##filter", "Search log", &query);
        if (ui::InputTextWithHint("##cmd",
                                  "exposure 1.2 | gravity -9.81 | save | play | stop | reload",
                                  &command, ImGuiInputTextFlags_EnterReturnsTrue)) {
            std::istringstream input(command);
            std::string cmd;
            input >> cmd;
            float value;
            if (cmd == "play")
                play();
            else if (cmd == "stop")
                stop();
            else if (cmd == "save")
                save();
            else if (cmd == "reload") {
                app.scripts.reload(true);
                app.note(app.scripts.message);
            } else if ((cmd == "gravity" || cmd == "exposure") && input >> value) {
                checkpoint();
                if (cmd == "gravity")
                    scene.gravity = value;
                else
                    scene.exposure = clamp(value, .01f, 10.f);
            } else
                app.note("Unknown command");
            command.clear();
        }
        for (auto it = app.log.rbegin(); it != app.log.rend(); ++it)
            if (it->find(query) != std::string::npos)
                ui::TextUnformatted(it->c_str());
    }
    ui::End();
}
void Editor::tools() {
    if (ui::Begin("Timeline")) {
        ui::BeginDisabled(bool(app.game));
        if (auto n = scene.find(active)) {
            ui::Text("Position / %s", n->name.c_str());
            if (ui::SliderFloat("Seconds", &cursor, 0, 10) && !n->keys.empty()) {
                if (ui::IsItemActivated())
                    checkpoint();
                n->position = sample(n->keys, cursor);
            }
            if (ui::Button("+ Key")) {
                checkpoint();
                std::erase_if(n->keys, [&](auto& k) { return abs(k.time - cursor) < .001f; });
                n->keys.push_back({cursor, n->position});
                std::ranges::sort(n->keys, {}, &Key::time);
            }
            ui::SameLine();
            if (ui::Button("Clear keys")) {
                checkpoint();
                n->keys.clear();
            }
            ui::SameLine();
            ui::Checkbox("Loop", &n->loop);
            for (auto k : n->keys)
                ui::Text("%.2fs     %.2f   %.2f   %.2f", k.time, k.value.x, k.value.y, k.value.z);
        } else
            ui::TextDisabled("Select an entity to animate.");
        ui::EndDisabled();
    }
    ui::End();
    if (settings) {
        ui::SetNextWindowSize({410, 450}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Project settings", &settings)) {
            ui::InputText("Scene name", &sceneName);
            if (ui::Button("Save as scene") && !sceneName.empty()) {
                app.file =
                    fs::path("assets") / (fs::path(sceneName).filename().string() + ".scene");
                save();
            }
            ui::SameLine();
            if (ui::Button("Set startup"))
                std::ofstream("assets/startup.txt") << app.file.generic_string();
            ui::SeparatorText("Rendering");
            ui::Checkbox("Shadows", &scene.shadows);
            ui::SameLine();
            ui::Checkbox("CSM + PCF", &scene.cascades);
            ui::SameLine();
            ui::Checkbox("Bloom", &scene.bloom);
            ui::Checkbox("Screen AO", &scene.ao);
            ui::SameLine();
            ui::Checkbox("Edge AA", &scene.fxaa);
            ui::InputText("Environment", &scene.environment);
            ui::SliderFloat("Exposure", &scene.exposure, .1f, 4);
            ui::SeparatorText("Simulation");
            ui::DragFloat("Gravity", &scene.gravity, .1f, -50, 50);
            ui::SliderFloat("Master gain", &scene.master, 0, 1);
            ui::SliderFloat("Low pass (Hz)", &scene.cutoff, 200, 20000);
            ui::SliderFloat("Room mix", &scene.reverb, 0, 1);
            if (ui::Button("WASD")) {
                app.input.keys = {65, 68, 87, 83, 32};
                std::ofstream("assets/input.txt") << "wasd";
            }
            ui::SameLine();
            if (ui::Button("Arrows")) {
                app.input.keys = {GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN, 32};
                std::ofstream("assets/input.txt") << "arrows";
            }
            ui::TextWrapped("Runtime: NexusPlayer --scene %s", app.file.string().c_str());
        }
        ui::End();
    }
    if (!shader.empty()) {
        bool show = true;
        ui::SetNextWindowSize({640, 480}, ImGuiCond_FirstUseEver);
        if (ui::Begin("Shader source", &show)) {
            ui::TextUnformatted(shader.c_str());
            ui::SameLine();
            if (ui::Button("Save GLSL")) {
                std::ofstream(shader) << shaderText;
                app.note("Saved GLSL. Vulkan: rebuild NexusShaders.");
            }
            ui::InputTextMultiline("##code", &shaderText, {-1, -1},
                                   ImGuiInputTextFlags_AllowTabInput);
        }
        ui::End();
        if (!show)
            shader.clear();
    }
}
} // namespace nx
