#include "platform/Studio.hpp"
#include <chrono>
#include <thread>
namespace nx {
Studio::Studio(Device& device, const fs::path& module, bool smoke)
    : gpu(device), scripts(module), test(smoke) {
    std::string startup = read("assets/startup.txt");
    if (read("assets/input.txt") == "arrows")
        input.keys = {GLFW_KEY_LEFT, GLFW_KEY_RIGHT, GLFW_KEY_UP, GLFW_KEY_DOWN, GLFW_KEY_SPACE};
    if (!startup.empty() && fs::is_regular_file(startup))
        file = startup;
    if (!scene.load(file)) {
        scene = Scene::sample();
        if (!test && !fs::exists(file))
            scene.save(file);
    }
    scripts.reload();
    note(scripts.message);
    note(std::string("Renderer: ") + gpu.name());
}
void Studio::note(std::string msg) {
    if (log.size() == 512)
        log.erase(log.begin());
    std::cout << msg << std::endl;
    log.push_back(std::move(msg));
}
void Studio::watch() {
    if (glfwGetTime() - lastCheck < .45)
        return;
    lastCheck = glfwGetTime();
    auto old = scripts.message;
    if (scripts.reload() || old != scripts.message)
        note(scripts.message);
    if (!geometry.error.empty()) {
        note("Error: " + geometry.error);
        geometry.error.clear();
    }
    std::error_code ec;
    auto stamp = fs::file_time_type::min();
    for (auto pass : {"lighting", "post"}) {
        auto t = fs::last_write_time(
            fs::path("assets") /
                (std::string(pass) + (std::string_view(gpu.name()) == "Vulkan" ? ".spv" : ".comp")),
            ec);
        if (!ec)
            stamp = std::max(stamp, t);
    }
    if (shaderStamp != fs::file_time_type{} && stamp != shaderStamp)
        note(gpu.reload() ? "Shaders reloaded" : gpu.error);
    shaderStamp = stamp;
}
ImTextureID Studio::render(const Scene& scene, const View& view, ImVec2 size,
                           const std::set<Id>& selection, bool grid) {
    float scale = min(1.f, min(maxWidth / size.x, maxHeight / size.y));
    int w = std::clamp(int(size.x * scale), 1, maxWidth),
        h = std::clamp(int(size.y * scale), 1, maxHeight);
    uv = {float(w) / maxWidth, float(h) / maxHeight};
    geometry.elapsed = game ? scripts.time : 0;
    return gpu.draw(geometry.pack(scene, view, w, h, selection, grid), w, h);
}
int run(int argc, char** argv, bool editor, Frame frame, bool standalone) {
    bool gl = false, test = false, requireVk = false;
    fs::path scene;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--gl")
            gl = true;
        else if (arg == "--vulkan")
            requireVk = true;
        else if (arg == "--smoke")
            test = true;
        else if (arg == "--sample") {
            return Scene::sample().save("assets/Studio.scene") ? 0 : 1;
        } else if (arg == "--scene" && i + 1 < argc)
            scene = fs::absolute(argv[++i]);
    }
    auto bin = fs::absolute(argv[0]).parent_path();
    if (!fs::exists("assets/lighting.spv") || fs::exists(bin / "assets/lighting.spv")) {
        for (auto dir : {bin, bin.parent_path(), bin.parent_path().parent_path()})
            if (fs::exists(dir / "assets/lighting.spv")) {
                fs::current_path(dir);
                break;
            }
    }
    if (!fs::exists("assets/lighting.comp")) {
        std::cerr << "Missing assets folder\n";
        return 1;
    }
    glfwSetErrorCallback([](int, const char* msg) { std::cerr << msg << '\n'; });
    if (!glfwInit())
        return 2;
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    if (editor || standalone) {
        if(editor) io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        for (auto path :
             {"C:/Windows/Fonts/segoeui.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
              "/System/Library/Fonts/Supplemental/Arial.ttf"})
            if (fs::is_regular_file(path)) {
                io.Fonts->AddFontFromFileTTF(path, standalone?21:17, nullptr, io.Fonts->GetGlyphRangesCyrillic());
                if(standalone)io.Fonts->AddFontFromFileTTF(path,82,nullptr,io.Fonts->GetGlyphRangesCyrillic());
                break;
            }
    }
    io.IniFilename = editor && !test ? "NexusLayout.ini" : nullptr;
    int result = 0;
    try {
        auto gpu = gl ? nullptr : vulkan(test);
        if (!gpu && !requireVk)
            gpu = openGL(test);
        if (!gpu)
            throw std::runtime_error("No graphics backend available");
        glfwSetWindowTitle(gpu->window, editor ? "Nexus Editor" : "Nexus Player");
        Studio app(*gpu, bin / ("NexusScripts" NEXUS_SUFFIX), test);
        if (!scene.empty()) {
            if (!app.scene.load(scene))
                throw std::runtime_error("Invalid scene");
            app.file = scene;
        }
        if (!editor)
            app.play();
        auto last = glfwGetTime();
        int frames = 0;
        while (!glfwWindowShouldClose(gpu->window)) {
            glfwPollEvents();
            if (!editor && !standalone && glfwGetKey(gpu->window, GLFW_KEY_ESCAPE))
                break;
            int w, h;
            glfwGetFramebufferSize(gpu->window, &w, &h);
            if (!w || !h) {
                glfwWaitEventsTimeout(.1);
                continue;
            }
            auto now = glfwGetTime();
            float dt = test ? 1.f / 60 : float(std::clamp(now - last, .0001, .1));
            last = now;
            app.watch();
            gpu->begin();
            ImGui::NewFrame();
            app.input.poll(gpu->window, io.WantTextInput ? Input::UI
                                        : app.game       ? Input::Game
                                                         : Input::Editor);
            if (app.game)
                app.game->update(dt, app.input);
            frame(app, dt);
            ImGui::Render();
            gpu->present();
            if (test) {
                ++frames;
                if (frames == 2)
                    glfwSetWindowSize(gpu->window, 920, 620);
                if (frames == 5)
                    glfwSetWindowSize(gpu->window, 1280, 800);
                if (editor && frames == 3)
                    app.play();
                if (editor && frames == 5)
                    app.game->pause();
                if (editor && frames == 6)
                    app.game.reset();
                if (frames == 8) {
                    app.note("Smoke completed");
                    break;
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        result = 3;
    }
    ImGui::DestroyContext();
    glfwTerminate();
    return result;
}
} // namespace nx
