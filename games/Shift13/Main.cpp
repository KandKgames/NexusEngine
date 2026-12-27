#include "platform/Studio.hpp"
#include "Level.hpp"
#include "Sound.hpp"
#include <cstdio>

namespace shift {
using glm::vec3;
using glm::vec4;
using nx::Node;
namespace ui = ImGui;
constexpr ImU32 white = IM_COL32(232, 237, 226, 255), amber = IM_COL32(255, 185, 76, 255),
                red = IM_COL32(248, 89, 61, 255), green = IM_COL32(123, 237, 197, 255);
constexpr ImU32 muted = IM_COL32(174, 199, 196, 255), dark = IM_COL32(5, 13, 16, 215);
struct Game {
    Level level;
    Sound sound;
    bool built{}, captured{}, silent{}, preview{};
    float timer{}, noticeTime{};
    std::string notice;
    vec2 previous{};
    std::array<std::array<Node*, 4>, 3> items{};
    Node* indicator{};
    std::vector<std::pair<Node*, vec3>> shadow;
    ImDrawList* draw{};
    ImVec2 screen{};
    float scale{};
    void build(nx::Studio& app) {
        built = true;
        glfwSetWindowTitle(app.gpu.window, "Смена 13  |  Nexus Engine");
        auto& scene = app.game->scene;
        auto box = [&](vec3 at, vec3 size, vec3 color, float emission = 0.f,
                       bool concrete = false) -> Node* {
            auto& n = scene.add(nx::Box, "Service", at, size);
            n.color = color;
            n.metallic = concrete ? 0 : .2f;
            n.emission = emission;
            return &n;
        };
        box({14, -.12f, 14}, {32, .24f, 32}, {.45f, .46f, .43f}, 0, true);
        box({14, 3.2f, 14}, {32, .2f, 32}, {.4f, .42f, .4f}, 0, true);
        for (int z = 0; z < width; z++)
            for (int x = 0; x < width;) {
                if (!wall({x, z})) {
                    ++x;
                    continue;
                }
                int first = x;
                while (x < width && wall({x, z}))
                    x++;
                box({(first + x - 1) * tile * .5f, 1.55f, z * tile},
                    {(x - first) * tile, 3.1f, tile}, {.63f, .65f, .6f}, 0, true);
            }
        // Overhead conduits and door frames identify the central service spine.
        for (int i = 0; i < 3; i++) {
            box({12.82f + i * .21f, 2.77f + i * .08f, 14}, {.17f, .17f, 25.2f},
                i == 1 ? vec3(.62f, .22f, .11f) : vec3(.23f, .31f, .29f));
        }
        for (float z : {6.95f, 12.55f, 18.15f, 23.75f}) {
            for (float x : {12.67f, 15.33f})
                box({x, 1.48f, z}, {.17f, 2.96f, .24f}, {.21f, .31f, .32f});
            box({14, 2.56f, z}, {2.8f, .19f, .24f}, {.19f, .25f, .24f});
            box({14, 2.45f, z}, {.7f, .035f, .12f}, {.61f, .9f, .89f}, .6f);
        }
        for (int i = 0; i < 3; i++) {
            vec3 p(fuses[i].x, .93f, fuses[i].y);
            items[i][0] = box(p, {.17f, .55f, .17f}, {1, .44f, .035f}, 2.4f);
            for (int j : {-1, 1})
                items[i][j == 1 ? 1 : 2] =
                    box(p + vec3(0, j * .27f, 0), {.23f, .12f, .23f}, {.6f, .37f, .09f}, .16f);
            items[i][3] = box(p, {.04f, .41f, .19f}, {1, .9f, .51f}, 3.f);
        }
        for (int i : {-1, 1}) {
            box({14 + i * .5f, 1.14f, 26.52f}, {.982f, 2.28f, .12f}, {.36f, .42f, .44f});
            box({14 + i * 1.07f, 1.2f, 26.47f}, {.14f, 2.4f, .15f}, {.17f, .19f, .22f});
            box({14 + i * .5f, 1.43f, 26.446f}, {.39f, .48f, .05f}, {.07f, .1f, .1f});
        }
        box({14, 2.4f, 26.48f}, {2.3f, .28f, .22f}, {.15f, .2f, .2f});
        indicator = box({14, 2.39f, 26.34f}, {1.07f, .11f, .06f}, {1, .03f, .02f}, 2.8f);
        auto part = [&](vec3 offset, vec3 size, int shape = nx::Box, float glow = 0.f) {
            auto n = box({}, size, glow ? vec3(1, .75f, .49f) : vec3(.028f, .035f, .031f), glow);
            n->shape = shape;
            shadow.emplace_back(n, offset);
            return n;
        };
        part({0, 1.44f, 0}, {.53f, 1.33f, .34f});
        part({0, 2.19f, .045f}, {.42f, .59f, .4f}, nx::Sphere);
        for (int side : {-1, 1}) {
            part({side * .15f, .51f, 0}, {.12f, 1.1f, .13f});
            part({side * .36f, 1.28f, .05f}, {.105f, 1.58f, .115f})->rotation.z = side * 6.f;
            part({side * .088f, 2.17f, .225f}, {.049f, .035f, .049f}, nx::Sphere, 2.2f);
        }
    }
    void message(std::string text, float seconds) {
        notice = std::move(text);
        noticeTime = seconds;
    }
    void controls(nx::Studio& app, float dt) {
        auto key = [](ImGuiKey k) { return ui::IsKeyPressed(k, false); };
        auto& g = level;
        auto w = app.gpu.window;
        bool focused = glfwGetWindowAttrib(w, GLFW_FOCUSED);
        if (g.mode == Mode::Playing && !focused && !app.test)
            g.mode = Mode::Pause;
        if (key(ImGuiKey_Escape)) {
            if (g.mode == Mode::Playing)
                g.mode = Mode::Pause;
            else if (g.mode == Mode::Pause)
                g.mode = Mode::Playing;
            else
                glfwSetWindowShouldClose(w, 1);
        }
        if (g.mode != Mode::Playing && key(ImGuiKey_Q))
            glfwSetWindowShouldClose(w, 1);
        if ((key(ImGuiKey_Enter) || key(ImGuiKey_Space) || ui::IsMouseClicked(0)) &&
            g.mode != Mode::Playing) {
            if (g.mode != Mode::Pause) {
                g = Level{};
                message("Найди три жёлтых предохранителя", 4);
            }
            g.mode = Mode::Playing;
            if (!app.test && !silent)
                sound.start();
        }
        bool lock = g.mode == Mode::Playing && !app.test;
        if (lock != captured) {
            captured = lock;
            glfwSetInputMode(w, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            double x, y;
            glfwGetCursorPos(w, &x, &y);
            previous = {float(x), float(y)};
        } else if (captured) {
            vec2 delta = app.input.mouse - previous;
            previous = app.input.mouse;
            g.yaw += delta.x * .0023f;
            g.pitch = std::clamp(g.pitch - delta.y * .0023f, -1.34f, 1.34f);
        }
        if (g.mode != Mode::Playing) {
            sound.update(0, 0);
            return;
        }
        noticeTime -= dt;
        g.yaw +=
            (int(ui::IsKeyDown(ImGuiKey_RightArrow)) - int(ui::IsKeyDown(ImGuiKey_LeftArrow))) *
            dt * 1.95f;
        if (key(ImGuiKey_F)) {
            g.light = !g.light;
            sound.cue(2);
        }
        if (key(ImGuiKey_E)) {
            auto cue = g.use();
            if (cue != Cue::None)
                sound.cue(2);
            if (cue == Cue::Locked)
                message("Нет питания. Нужны три предохранителя.", 2.6f);
            if (cue == Cue::Pickup) {
                if (g.count == 1)
                    message("Кто-то идёт. Держи его в луче фонаря.", 5);
                else if (g.count == 2)
                    message("Остался один предохранитель.", 2.5f);
                else
                    message("Питание восстановлено. Вернись к лифту.", 4);
            }
        }
        g.tick(dt, app.input.movement, ui::IsKeyDown(ImGuiKey_LeftShift));
        if (g.stepDistance > .94f) {
            sound.cue(1);
            g.stepDistance = 0;
        }
        if (g.mode == Mode::Lost)
            sound.cue(3);
        auto diff = g.enemy - g.player;
        sound.update(g.count ? std::clamp(1.f - glm::length(diff) / 12, 0.f, 1.f) : 0.f,
                     glm::dot(diff, vec2(-g.forward().y, g.forward().x)) /
                         std::max(.01f, glm::length(diff)));
    }
    void render(nx::Studio& app) {
        auto& g = level;
        bool title = g.mode == Mode::Title;
        for (int i = 0; i < 3; i++)
            for (auto* n : items[i]) {
                n->visible = !title && !g.taken[i];
                n->position.y = .99f + .08f * std::sin(timer * 2.7f + i) +
                                (n == items[i][1]   ? .27f
                                 : n == items[i][2] ? -.27f
                                                    : 0);
                n->rotation.y = timer * 40;
            }
        indicator->color = g.count == 3 ? vec3(.02f, 1, .43f) : vec3(1, .045f, .017f);
        vec2 direction = g.player - g.enemy;
        float angle = std::atan2(direction.x, direction.y);
        for (auto& [node, off] : shadow) {
            node->visible = g.count > 0 || title;
            auto anchor = title ? vec2(14.86f, 15.95f) : g.enemy;
            node->position =
                vec3(anchor.x, 0, anchor.y) + glm::angleAxis(angle, vec3(0, 1, 0)) * off;
            node->rotation.y = glm::degrees(angle);
        }
        nx::View camera;
        auto f = g.forward();
        float bob = .028f * std::sin(g.phase);
        camera.eye = {g.player.x, 1.61f + bob, g.player.y};
        camera.target =
            camera.eye + vec3(f.x * std::cos(g.pitch), std::sin(g.pitch), f.y * std::cos(g.pitch));
        if (title) {
            camera.eye = {13.38f, 1.38f, 22.4f};
            camera.target = {12.99f, 1.47f, 14};
        }
        int w = std::max(16, int(screen.x * .68f)), h = std::max(16, int(screen.y * .68f));
        float factor = std::min({1.f, float(nx::maxWidth) / w, float(nx::maxHeight) / h});
        w = int(w * factor);
        h = int(h * factor);
        auto data = app.geometry.pack(app.game->scene, camera, w, h, {}, false);
        // Slightly wider horizontal coverage than the editor camera.
        data[1] *= 1.43f;
        data[2] *= 1.43f;
        float danger =
            g.count ? std::clamp(1 - glm::distance(g.player, g.enemy) / 7.f, 0.f, 1.f) : 0.f;
        data[9] = {g.light ? 1 : 0, timer, danger, g.count == 3 ? 1 : 0};
        for (int i = 0; i < 3; i++)
            data[8][i + 1] = (title || g.taken[i]) ? 0 : 1;
        auto image = app.gpu.draw(data, w, h);
        draw->AddImage(image, {0, 0}, screen, {0, 0},
                       {float(w) / nx::maxWidth, float(h) / nx::maxHeight});
    }
    void text(float x, float y, float size, ImU32 color, const char* s, bool center = false) {
        auto& fonts = ui::GetIO().Fonts->Fonts;
        auto font = fonts[size > 34 && fonts.Size > 1 ? 1 : 0];
        float width = font->CalcTextSizeA(size * scale, 10000, 0, s).x;
        draw->AddText(font, size * scale, {x - (center ? width * .5f : 0), y}, color, s);
    }
    void map() {
        auto& g = level;
        float unit = std::min(screen.x, screen.y) * .055f;
        float x = (screen.x - 11 * unit) * .5f, y = (screen.y - 11 * unit) * .5f;
        draw->AddRectFilled({x - 14, y - 14}, {x + 11 * unit + 14, y + 11 * unit + 14},
                            IM_COL32(3, 10, 12, 249), 7);
        for (int j = 0; j < width; j++)
            for (int i = 0; i < width; i++)
                if (!wall({i, j}))
                    draw->AddRectFilled({x + i * unit, y + j * unit},
                                        {x + (i + 1) * unit, y + (j + 1) * unit},
                                        IM_COL32(50, 72, 74, 255));
        auto pos = [&](vec2 p) {
            return ImVec2(x + (p.x / tile + .5f) * unit, y + (p.y / tile + .5f) * unit);
        };
        for (int i = 0; i < 3; i++)
            if (!g.taken[i])
                draw->AddCircleFilled(pos(fuses[i]), unit * .18f, amber);
        auto exit = pos(lift);
        draw->AddRectFilled({exit.x - unit * .4f, exit.y},
                            {exit.x + unit * .4f, exit.y + unit * .22f},
                            g.count == 3 ? green : red);
        auto p = pos(g.player);
        draw->AddCircleFilled(p, unit * .17f, white);
        draw->AddLine(p, pos(g.player + g.forward() * 1.7f), white, 3);
        text(screen.x * .5f, y - 49 * scale, 20, white, "ПЛАН ПОДВАЛА     /     -13", true);
        text(screen.x * .5f, y + 11 * unit + 23 * scale, 17, white,
             "Белая точка - ты     /     Жёлтые - предохранители     /     Полоса - лифт", true);
    }
    void hud() {
        auto& g = level;
        float x = screen.x * .067f, y = screen.y * .28f, cx = screen.x * .5f, cy = screen.y * .5f;
        if (g.mode != Mode::Playing) {
            draw->AddRectFilledMultiColor({0, 0}, screen, IM_COL32(2, 7, 9, 249),
                                          IM_COL32(2, 7, 9, 24), IM_COL32(2, 7, 9, 80),
                                          IM_COL32(2, 7, 9, 248));
            if (g.mode == Mode::Lost)
                draw->AddRectFilled({0, 0}, screen, IM_COL32(85, 1, 0, 95));
            text(x, y - 38 * scale, 17, amber, "СЛУЖЕБНЫЙ УРОВЕНЬ     /     -13");
            const char* heading = g.mode == Mode::Title  ? "СМЕНА 13"
                                  : g.mode == Mode::Won  ? "ТЫ ВЫБРАЛСЯ"
                                  : g.mode == Mode::Lost ? "ОН НАШЁЛ ТЕБЯ"
                                                         : "ПАУЗА";
            text(x, y, 68, g.mode == Mode::Lost ? red : white, heading);
            draw->AddRectFilled({x, y + 90 * scale}, {x + 63 * scale, y + 93 * scale}, amber);
            text(x, y + 120 * scale, 21, white,
                 g.mode == Mode::Won    ? "Лифт поднялся. Внизу остались шаги."
                 : g.mode == Mode::Lost ? "Свет фонаря удерживает его на месте."
                                        : "Верни питание лифту. Найди три предохранителя.");
            text(x, y + 156 * scale, 18, muted,
                 g.mode == Mode::Won ? "Смена окончена."
                                     : "Если услышишь шаги, направь свет на силуэт.");
            text(x, y + 225 * scale, 22, amber,
                 g.mode == Mode::Title   ? "[ ENTER ]   Начать смену"
                 : g.mode == Mode::Pause ? "[ ENTER ]   Продолжить"
                                         : "[ ENTER ]   Сыграть снова");
            text(x, y + 265 * scale, 17, muted, "[ Q ]   Выйти");
            text(x, screen.y - 55 * scale, 17, muted,
                 "WASD   Ходьба      SHIFT   Бег      E   Действие      F   Фонарь      TAB   "
                 "Карта      ESC   Пауза");
            return;
        }
        char counter[100];
        std::snprintf(counter, sizeof counter, "ПРЕДОХРАНИТЕЛИ     %d / 3", g.count);
        text(28 * scale, 24 * scale, 18, white, counter);
        for (int i = 0; i < 3; i++)
            draw->AddRectFilled({(29 + i * 62) * scale, 52 * scale},
                                {(84 + i * 62) * scale, 56 * scale},
                                i < g.count ? amber : IM_COL32(74, 92, 94, 255));
        text(28 * scale, screen.y - 46 * scale, 17, muted, "TAB   План подвала");
        text(screen.x - 170 * scale, screen.y - 46 * scale, 17, g.light ? white : amber,
             g.light ? "F   Фонарь вкл." : "F   Фонарь выкл.");
        draw->AddCircleFilled({cx, cy}, 2.3f * scale, g.frozen ? amber : white);
        if (g.frozen)
            text(cx, cy + 21 * scale, 16, amber, "В ЛУЧЕ", true);
        int near = g.nearby();
        if (near >= 0)
            text(cx, cy + 66 * scale, 22, amber,
                 near == 3 ? "E   Вызвать лифт" : "E   Взять предохранитель", true);
        if (noticeTime > 0 || g.count == 3) {
            float h = screen.y - 110 * scale;
            draw->AddRectFilled({cx - 242 * scale, h - 10 * scale},
                                {cx + 242 * scale, h + 32 * scale}, dark, 5);
            text(cx, h, 20, white, noticeTime > 0 ? notice.c_str() : "Вернись к лифту", true);
        }
        if (ui::IsKeyDown(ImGuiKey_Tab))
            map();
    }
    void frame(nx::Studio& app, float dt) {
        if (!built) {
            build(app);
            if (preview && app.test) {
                level.mode = Mode::Playing;
                level.player = {14, 18.3f};
                level.enemy = {14, 11};
                level.count = 1;
                level.taken[0] = true;
            }
        }
        timer += dt;
        screen = ui::GetIO().DisplaySize;
        scale = std::min(screen.x / 1200.f, screen.y / 700.f);
        draw = ui::GetBackgroundDrawList();
        controls(app, dt);
        render(app);
        hud();
    }
};
} // namespace shift
int main(int argc, char** argv) {
    shift::Game game;
    for (int i = 1; i < argc; i++) {
        if (std::string_view(argv[i]) == "--silent")
            game.silent = true;
        if (std::string_view(argv[i]) == "--preview")
            game.preview = true;
    }
    return nx::run(
        argc, argv, false, [&](nx::Studio& app, float dt) { game.frame(app, dt); }, true);
}
