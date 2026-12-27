#include "Level.hpp"
#include <iostream>
using namespace shift;
#define TEST(x)                                                                                    \
    if (!(x)) {                                                                                    \
        std::cerr << "Failed at line " << __LINE__ << std::endl;                                   \
        return 1;                                                                                  \
    }
int main() {
    Level g;
    g.mode = Mode::Playing;
    g.yaw = 3.14f;
    TEST(g.use() == Cue::Locked);
    for (int i = 0; i < 80; i++)
        g.tick(.016f, {0, -1}, true);
    TEST(clear(g.player) && g.player.y < lift.y);
    g = Level{};
    g.mode = Mode::Playing;
    for (auto goal : {cell(fuses[0]), cell(fuses[1]), cell(fuses[2]), cell(lift)}) {
        for (int i = 0; cell(g.player) != goal && i < 50; ++i) {
            auto next = path(cell(g.player), goal);
            TEST(!wall(next) && next != cell(g.player));
            TEST(visible(g.player, vec2(next) * tile, .2f));
            auto target = vec2(next) * tile;
            for (int step = 0; step < 60 && glm::distance(g.player, target) > .04f; step++) {
                auto delta = target - g.player;
                g.yaw = std::atan2(delta.x, -delta.y);
                g.tick(1.f / 60, {0, -1}, true);
                TEST(g.mode == Mode::Playing && clear(g.player));
            }
            TEST(glm::distance(g.player, target) < .04f);
        }
        TEST(cell(g.player) == goal);
        if (goal != cell(lift)) {
            TEST(g.use() == Cue::Pickup);
            TEST(g.use() == Cue::None);
        }
    }
    TEST(g.count == 3);
    g.yaw = 3.14f;
    TEST(g.use() == Cue::Escape && g.mode == Mode::Won);
    g = Level{};
    g.mode = Mode::Playing;
    g.count = 1;
    g.player = fuses[0];
    auto before = g.enemy;
    for (int i = 0; i < 120; i++)
        g.tick(1.f / 60, {}, false);
    TEST(g.frozen && g.enemy == before);
    g.light = false;
    for (int i = 0; i < 700; i++)
        g.tick(1.f / 60, {}, false);
    TEST(g.mode == Mode::Lost);
    for (int z = 1; z < 10; z++)
        for (int x = 1; x < 10; x++)
            if (!wall({x, z})) {
                g = Level{};
                g.mode = Mode::Playing;
                g.count = 3;
                g.light = false;
                g.player = vec2(x, z) * tile;
                for (int i = 0; i < 1400 && g.mode == Mode::Playing; i++) {
                    g.tick(.025f, {}, false);
                    TEST(clear(g.enemy, .08f));
                }
                TEST(g.mode == Mode::Lost);
            }
    std::cout << "Escape, collision, lamp, pursuit and loss OK\n";
}
