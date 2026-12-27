#include "Editor.hpp"
namespace nx {
void Editor::preview(const fs::path& path) {
    auto ext = path.extension();
    auto key = path.generic_string();
    auto& thumb = previews[key];
    std::error_code ec;
    auto stamp = fs::last_write_time(path, ec);
    if (thumb.stamp != stamp) {
        thumb = {};
        thumb.stamp = stamp;
        if (ext == ".gltf" || ext == ".glb") {
            auto& mesh = app.geometry.load(key);
            if (!mesh.tree.empty()) {
                auto lo = vec3(mesh.tree[0]), hi = vec3(mesh.tree[1]);
                auto center = (lo + hi) * .5f;
                float scale = 36.f / max(.01f, length(hi - lo));
                auto project = [&](vec3 p) {
                    auto q = (p - center) * scale;
                    return ImVec2(q.x * .85f - q.z * .5f, -q.y + .22f * (q.x + q.z));
                };
                auto stride = std::max(size_t(1), mesh.triangles.size() / 96);
                for (size_t i = 0; i < mesh.triangles.size(); i += stride) {
                    auto& tri = mesh.triangles[i];
                    thumb.points.push_back(project(tri.a));
                    thumb.points.push_back(project(tri.b));
                    thumb.points.push_back(project(tri.c));
                }
            }
        } else if (ext == ".png" || ext == ".jpeg" || ext == ".jpg") {
            Packet image;
            image.emplace_back(0);
            if (auto k = app.geometry.image(image, key)) {
                int w = int(image[k].x), h = int(image[k].y);
                for (int y = 0; y < 12; y++)
                    for (int x = 0; x < 16; x++) {
                        int index = (y * h / 12) * w + (x * w / 16);
                        thumb.pixels.push_back(0xff000000u |
                                               unsigned(image[k + 1 + index / 4][index % 4]));
                    }
            }
        } else if (ext == ".mat" || ext == ".scene" || ext == ".prefab") {
            Scene s;
            if (s.load(path))
                for (auto& [id, n] : s.nodes) {
                    if (n.shape == Empty || n.shape == Sun || n.shape == Camera || n.shape == Plane)
                        continue;
                    thumb.swatches.push_back(
                        ui::ColorConvertFloat4ToU32({n.color.r, n.color.g, n.color.b, 1}));
                    if (thumb.swatches.size() >= 4)
                        break;
                }
        }
    }
    auto a = ui::GetItemRectMin(), b = ui::GetItemRectMax();
    ImVec2 center{(a.x + b.x) * .5f, (a.y + b.y) * .5f};
    auto draw = ui::GetWindowDrawList();
    auto point = [&](ImVec2 p) { return ImVec2(center.x + p.x, center.y + p.y); };
    for (size_t i = 0; i < thumb.points.size(); i += 3)
        draw->AddTriangle(point(thumb.points[i]), point(thumb.points[i + 1]),
                          point(thumb.points[i + 2]), IM_COL32(178, 241, 247, 170));
    for (int i = 0; i < int(thumb.pixels.size()); ++i) {
        float x = center.x - 32 + 4 * (i % 16), y = center.y - 18 + 3 * (i / 16);
        draw->AddRectFilled({x, y}, {x + 4, y + 3}, thumb.pixels[i]);
    }
    for (int i = 0; i < int(thumb.swatches.size()); ++i) {
        float x = center.x + 15.f * (i - (int(thumb.swatches.size()) - 1) * .5f);
        draw->AddCircleFilled({x, center.y}, 10, thumb.swatches[i]);
        draw->AddCircleFilled({x - 3, center.y - 4}, 3, IM_COL32(255, 255, 255, 76));
    }
}
} // namespace nx
