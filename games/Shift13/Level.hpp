#pragma once
#include <glm/glm.hpp>
#include <array>
#include <queue>
#include <algorithm>
#include <cmath>

namespace shift {
using glm::ivec2;
using glm::vec2;
constexpr int width = 11;
constexpr float tile = 2.8f;
constexpr const char* plan[] = {"###########", "#...#.....#", "#.#.#.###.#", "#.#...#...#",
                                "#.###.#.#.#", "#...#...#.#", "###.#.###.#", "#...#.....#",
                                "#.###.###.#", "#.........#", "###########"};
constexpr std::array<ivec2, 4> dirs = {ivec2{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
constexpr std::array<vec2, 3> fuses = {vec2(5, 5) * tile, vec2(1, 7) * tile, vec2(9, 1) * tile};
constexpr vec2 lift = vec2(5, 9.45f) * tile;
inline bool wall(ivec2 cell) {
    return cell.x < 0 || cell.y < 0 || cell.x >= width || cell.y >= width ||
           plan[cell.y][cell.x] == '#';
}
inline ivec2 cell(vec2 p) { return ivec2(glm::floor(p / tile + .5f)); }
inline int index(ivec2 c) { return c.y * width + c.x; }
inline bool clear(vec2 p, float r = .24f) {
    for (float dx : {-r, r})
        for (float dz : {-r, r})
            if (wall(cell(p + vec2(dx, dz))))
                return false;
    return true;
}
inline bool visible(vec2 a, vec2 b, float radius = 0) {
    int steps = 1 + int(glm::distance(a, b) / .12f);
    for (int i = 1; i <= steps; i++)
        if (!clear(glm::mix(a, b, float(i) / steps), radius))
            return false;
    return true;
}
/// Return the adjacent tile on a shortest path through the service corridors.
inline ivec2 path(ivec2 from, ivec2 goal) {
    if (wall(from) || wall(goal) || from == goal)
        return from;

    std::array<bool, width * width> seen{};
    std::queue<ivec2> queue;
    queue.push(goal);
    seen[index(goal)] = true;
    while (!queue.empty()) {
        auto here = queue.front();
        queue.pop();
        for (auto d : dirs) {
            auto next = here + d;
            if (wall(next) || seen[index(next)])
                continue;
            if (next == from)
                return here;
            seen[index(next)] = true;
            queue.push(next);
        }
    }
    return from;
}
enum class Mode { Title, Playing, Pause, Lost, Won };
enum class Cue { None, Pickup, Locked, Escape, Caught };
struct Level {
    Mode mode = Mode::Title;
    vec2 player = vec2(5, 9) * tile, enemy = vec2(5, 1) * tile, waypoint = enemy;
    std::array<bool, 3> taken{};
    int count{};
    float yaw{}, pitch{}, phase{}, elapsed{}, grace{}, stepDistance{};
    bool light = true, frozen = false;
    vec2 forward() const { return {std::sin(yaw), -std::cos(yaw)}; }
    int nearby() const {
        for (int i = 0; i < 3; i++)
            if (!taken[i] && glm::distance(player, fuses[i]) < 1.65f && visible(player, fuses[i]))
                return i;
        if (glm::distance(player, lift) < 2.05f && glm::dot(forward(), vec2(0, 1)) > .28f)
            return 3;
        return -1;
    }
    Cue use() {
        if (mode != Mode::Playing)
            return Cue::None;
        int i = nearby();
        if (i < 0)
            return Cue::None;
        if (i == 3) {
            if (count != 3)
                return Cue::Locked;
            mode = Mode::Won;
            return Cue::Escape;
        }
        taken[i] = true;
        count++;
        grace = 2.5f;
        return Cue::Pickup;
    }
    void tick(float dt, vec2 movement, bool sprint) {
        if (mode != Mode::Playing)
            return;
        elapsed += dt;
        grace = std::max(0.f, grace - dt);
        vec2 f = forward(),
             v = (vec2(-f.y, f.x) * movement.x - f * movement.y) * (sprint ? 4.4f : 2.7f) * dt;
        auto old = player;
        if (clear(player + vec2(v.x, 0)))
            player.x += v.x;
        if (clear(player + vec2(0, v.y)))
            player.y += v.y;
        float distance = glm::length(player - old);
        phase += distance * 5;
        stepDistance += distance;
        if (!count)
            return;
        auto delta = enemy - player;
        float range = glm::length(delta);
        frozen = light && range < 13 && range > .001f &&
                 glm::dot(f, delta / range) * std::cos(pitch) > .915f && visible(player, enemy);
        // A brief after-effect lets the player slip past in a narrow hallway.
        if (frozen && range < 7.f)
            grace = std::max(grace, 1.15f);
        if (!frozen && grace <= 0) {
            if (visible(enemy, player, .16f))
                waypoint = player;
            else if (glm::distance(enemy, waypoint) < .04f || !visible(enemy, waypoint, .12f)) {
                auto at = cell(enemy);
                auto next = vec2(path(at, cell(player))) * tile;
                waypoint = visible(enemy, next, .12f) ? next : vec2(at) * tile;
            }
            vec2 step = waypoint - enemy;
            if (glm::length(step) > .001f)
                enemy +=
                    glm::normalize(step) * std::min(glm::length(step), dt * (1.15f + .26f * count));
            if (glm::distance(enemy, player) < .78f)
                mode = Mode::Lost;
        }
    }
};
} // namespace shift
