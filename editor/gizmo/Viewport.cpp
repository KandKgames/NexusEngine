#include "Editor.hpp"
namespace nx {
void Editor::viewport(float dt) {
    if (!ui::Begin("Viewport")) {
        ui::End();
        return;
    }
    if (tab("Scene", !gameView))
        gameView = false;
    ui::SameLine();
    if (tab("Game", gameView))
        gameView = true;
    if (!gameView) {
        if (ui::GetContentRegionAvail().x > 520)
            ui::SameLine();
        if (tab("Move", op == ImGuizmo::TRANSLATE))
            op = ImGuizmo::TRANSLATE;
        ui::SameLine();
        if (tab("Rotate", op == ImGuizmo::ROTATE))
            op = ImGuizmo::ROTATE;
        ui::SameLine();
        if (tab("Scale", op == ImGuizmo::SCALE))
            op = ImGuizmo::SCALE;
        ui::SameLine();
        if (ui::Button(local ? "Local" : "World"))
            local = !local;
        ui::SameLine();
        if (ui::Button(view.ortho ? "Ortho" : "Persp"))
            view.ortho = !view.ortho;
        ui::SameLine();
        if (ui::Button("..."))
            ui::OpenPopup("Options");
        if (ui::BeginPopup("Options")) {
            ui::Checkbox("Grid", &grid);
            ui::Checkbox("Wireframe / bounds", &wire);
            ui::Checkbox("Snap", &snap);
            ui::DragFloat("Snap step", &step, .05f, .01f, 90);
            if (ui::Button("Reset camera"))
                view = View{};
            ui::EndPopup();
        }
    }
    auto size = ui::GetContentRegionAvail();
    auto p = ui::GetCursorScreenPos();
    if (size.x < 8 || size.y < 8) {
        ui::End();
        return;
    }
    auto& source = app.game ? app.game->scene : scene;
    View cam = view;
    if (gameView) {
        cam = View{};
        cam.game(source);
    }
    auto tex =
        app.render(source, cam, size, gameView ? std::set<Id>{} : selected, !gameView && grid);
    ui::Image(tex, size, {0, 0}, app.uv);
    bool hover = ui::IsItemHovered();
    auto& io = ui::GetIO();
    auto* draw = ui::GetWindowDrawList();
    draw->PushClipRect(p, {p.x + size.x, p.y + size.y}, true);
    if (!gameView) {
        auto v = cam.view(), proj = cam.project(size.x / size.y);
        auto project = [&](vec3 at) {
            auto q = proj * v * vec4(at, 1);
            if (q.w < .001f)
                return ImVec2(-10000, -10000);
            return ImVec2(p.x + (q.x / q.w + 1) * size.x * .5f,
                          p.y + (1 - q.y / q.w) * size.y * .5f);
        };
        if (hover) {
            auto forward = normalize(view.target - view.eye);
            auto right = normalize(cross(forward, vec3(0, 1, 0)));
            if (ui::IsMouseDown(1)) {
                auto yaw = angleAxis(-io.MouseDelta.x * .004f, vec3(0, 1, 0));
                auto pitch = angleAxis(-io.MouseDelta.y * .004f, right);
                auto next = normalize(yaw * pitch * forward);
                if (abs(next.y) < .995f)
                    forward = next;
                view.eye += (right * app.input.movement.x - forward * app.input.movement.y) * dt *
                            (io.KeyShift ? 12.f : 5.f);
                view.target = view.eye + forward;
            }
            if (view.ortho)
                view.span = clamp(view.span - io.MouseWheel, 1.f, 100.f);
            else {
                view.eye += forward * io.MouseWheel * .6f;
                view.target += forward * io.MouseWheel * .6f;
            }
            if (ui::IsKeyPressed(ImGuiKey_F, false) && scene.find(active)) {
                view.target = vec3(scene.matrix(active)[3]);
                view.eye = view.target - forward * 5.f;
            }
        }
        for (auto& [id, n] : source.nodes) {
            auto m = source.matrix(id);
            auto center = project(m[3]);
            if (n.shape == Sun || n.shape == Camera)
                draw->AddText(center, IM_COL32(246, 204, 120, 255), marks[n.shape]);
            if (wire && n.shape == Model) {
                auto& mesh = app.geometry.load(n.asset);
                for (size_t i = 0; i < mesh.triangles.size() && i < 12000; i++) {
                    auto& t = mesh.triangles[i];
                    draw->AddTriangle(project(m * vec4(t.a, 1)), project(m * vec4(t.b, 1)),
                                      project(m * vec4(t.c, 1)), IM_COL32(147, 204, 255, 140));
                }
            }
            if ((wire || selected.contains(id)) && n.shape != Plane) {
                auto corner = [&](int i) {
                    return project(m * vec4((i & 1) ? .5f : -.5f, (i & 2) ? .5f : -.5f,
                                            (i & 4) ? .5f : -.5f, 1));
                };
                for (int i = 0; i < 8; i++)
                    for (int bit : {1, 2, 4})
                        if (!(i & bit))
                            draw->AddLine(corner(i), corner(i | bit),
                                          selected.contains(id) ? IM_COL32(101, 193, 255, 190)
                                                                : IM_COL32(200, 218, 250, 100));
            }
        }
        ImGuizmo::SetOrthographic(view.ortho);
        ImGuizmo::SetDrawlist(draw);
        ImGuizmo::SetRect(p.x, p.y, size.x, size.y);
        bool usingGizmo = false;
        if (auto n = scene.find(active); n && !app.game) {
            auto m = scene.matrix(active);
            vec3 snapValue(step);
            mat4 delta(1);
            if (ImGuizmo::Manipulate(value_ptr(v), value_ptr(proj), op,
                                     local ? ImGuizmo::LOCAL : ImGuizmo::WORLD, value_ptr(m),
                                     value_ptr(delta), snap ? value_ptr(snapValue) : nullptr)) {
                if (!dragging)
                    checkpoint();
                dragging = true;
                std::map<Id, mat4> localMatrices;
                for (auto id : selected) {
                    auto& node = scene.nodes.at(id);
                    bool inherited = false;
                    for (auto parent = node.parent; parent; parent = scene.nodes.at(parent).parent)
                        inherited |= selected.contains(parent);
                    if (!inherited)
                        localMatrices[id] = inverse(scene.matrix(node.parent)) *
                                            (id == active ? m : delta * scene.matrix(id));
                }
                for (auto& [id, transform] : localMatrices) {
                    auto& node = scene.nodes.at(id);
                    ImGuizmo::DecomposeMatrixToComponents(
                        value_ptr(transform), value_ptr(node.position), value_ptr(node.rotation),
                        value_ptr(node.scale));
                    node.scale = max(node.scale, vec3(.001f));
                }
            }
            usingGizmo = ImGuizmo::IsUsing() || ImGuizmo::IsOver();
        }
        if (!ui::IsMouseDown(0))
            dragging = false;
        if (!app.game && hover && !usingGizmo && ui::IsMouseClicked(0)) {
            start = io.MousePos;
            marquee = true;
        }
        if (marquee) {
            auto end = io.MousePos;
            ImRect rect(start, start);
            rect.Add(end);
            bool box = rect.GetWidth() + rect.GetHeight() > 6;
            if (box) {
                draw->AddRectFilled(rect.Min, rect.Max, IM_COL32(80, 154, 255, 40));
                draw->AddRect(rect.Min, rect.Max, IM_COL32(80, 154, 255, 200));
            }
            if (ui::IsMouseReleased(0)) {
                marquee = false;
                if (box) {
                    if (!io.KeyCtrl)
                        select(0);
                    for (auto& [id, n] : scene.nodes)
                        if (rect.Contains(project(scene.matrix(id)[3]))) {
                            selected.insert(id);
                            active = id;
                        }
                } else
                    select(app.geometry.pick(
                               scene, view, size.x / size.y,
                               {2 * (end.x - p.x) / size.x - 1, 1 - 2 * (end.y - p.y) / size.y}),
                           io.KeyCtrl);
            }
        }
        char stats[160];
        snprintf(stats, sizeof stats, "%zu entities   %zu mesh tris   %d compute passes",
                 source.nodes.size(), app.geometry.triangles,
                 source.cascades && source.shadows ? 4 : 3);
        draw->AddRectFilled({p.x + 6, p.y + size.y - 28},
                            {p.x + std::min(size.x, 334.f), p.y + size.y - 5},
                            IM_COL32(12, 18, 26, 190), 4);
        draw->AddText({p.x + 13, p.y + size.y - 23}, IM_COL32(211, 223, 236, 255), stats);
    }
    draw->PopClipRect();
    ui::End();
}
} // namespace nx
