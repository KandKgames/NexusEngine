#include "Editor.hpp"
namespace nx {
void Editor::hierarchy() {
    if (!ui::Begin("Hierarchy")) {
        ui::End();
        return;
    }
    ui::BeginDisabled(bool(app.game));
    ui::SetNextItemWidth(-40);
    ui::InputTextWithHint("##find", "Filter entities", &search);
    ui::SameLine();
    if (ui::Button("+"))
        ui::OpenPopup("Create");
    if (ui::BeginPopup("Create")) {
        for (int i = 0; i < 8; i++)
            if (ui::MenuItem(shapes[i]))
                create(i);
        ui::EndPopup();
    }
    ui::TextDisabled("%s   /   %zu", sceneName.c_str(), scene.nodes.size());
    auto target = [&](Id parent) {
        if (ui::BeginDragDropTarget()) {
            if (auto payload = ui::AcceptDragDropPayload("NODE")) {
                auto child = *static_cast<const Id*>(payload->Data);
                auto old = scene;
                if (scene.reparent(child, parent))
                    history.push(old);
            }
            ui::EndDragDropTarget();
        }
    };
    target(0);
    ui::Separator();
    std::function<void()> pending;
    std::vector<Id> visible;
    std::function<void(Id)> visit = [&](Id parent) {
        for (auto& [id, n] : scene.nodes) {
            if (search.empty() ? n.parent != parent : n.name.find(search) == std::string::npos)
                continue;
            visible.push_back(id);
            ui::PushID(int(id));
            bool leaf = !search.empty() || std::ranges::none_of(scene.nodes, [&](auto& it) {
                return it.second.parent == id;
            });
            int flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen |
                        ImGuiTreeNodeFlags_SpanAvailWidth | (leaf ? ImGuiTreeNodeFlags_Leaf : 0) |
                        (selected.contains(id) ? ImGuiTreeNodeFlags_Selected : 0);
            bool expanded = ui::TreeNodeEx("entity", flags, "%s %s%s", marks[n.shape],
                                           n.name.c_str(), n.script.empty() ? "" : "  +");
            if (ui::IsItemClicked() && !ui::IsItemToggledOpen()) {
                if (ui::GetIO().KeyShift && active) {
                    auto from = active;
                    pending = [&, id, from] {
                        auto a = std::ranges::find(visible, from),
                             b = std::ranges::find(visible, id);
                        if (a != visible.end() && b != visible.end()) {
                            if (a > b)
                                std::swap(a, b);
                            selected = {};
                            selected.insert(a, b + 1);
                            active = id;
                        }
                    };
                } else
                    select(id, ui::GetIO().KeyCtrl);
            }
            if (ui::BeginDragDropSource()) {
                ui::SetDragDropPayload("NODE", &id, sizeof id);
                ui::TextUnformatted(n.name.c_str());
                ui::EndDragDropSource();
            }
            target(id);
            if (ui::BeginPopupContextItem()) {
                if (!selected.contains(id))
                    select(id);
                auto previousName = n.name;
                if (ui::InputText("Rename", &n.name) && ui::IsItemActivated()) {
                    auto next = n.name;
                    n.name = previousName;
                    checkpoint();
                    n.name = next;
                }
                if (ui::MenuItem("New child"))
                    pending = [&, id] {
                        create(Empty);
                        scene.reparent(active, id);
                    };
                if (ui::MenuItem("Duplicate"))
                    pending = [&] {
                        copy();
                        paste();
                    };
                if (ui::MenuItem("Delete"))
                    pending = [&] { remove(); };
                if (ui::MenuItem("Save prefab")) {
                    auto path = folder / ("Entity-" + std::to_string(id) + ".prefab");
                    if (scene.subtree(id).save(path)) {
                        checkpoint();
                        n.prefab = path.generic_string();
                        metadata(path);
                        app.note("Prefab saved");
                    }
                }
                if (!n.prefab.empty() && ui::MenuItem("Revert to prefab"))
                    pending = [&, id] {
                        auto path = scene.nodes.at(id).prefab;
                        Scene prefab;
                        if (prefab.load(path)) {
                            checkpoint();
                            auto parent = scene.nodes.at(id).parent;
                            scene.erase(id);
                            select(scene.insert(prefab, 0, parent));
                            if (auto n = scene.find(active))
                                n->prefab = path;
                        }
                    };
                ui::EndPopup();
            }
            if (expanded) {
                if (!leaf)
                    visit(id);
                ui::TreePop();
            }
            ui::PopID();
        }
    };
    visit(0);
    if (pending)
        pending();
    ui::EndDisabled();
    ui::End();
}
void Editor::inspector() {
    if (!ui::Begin("Inspector")) {
        ui::End();
        return;
    }
    auto* n = scene.find(active);
    if (!n) {
        ui::TextDisabled("Select an entity");
        ui::End();
        return;
    }
    ui::BeginDisabled(bool(app.game));
    ui::TextDisabled("ID %u   /   %zu selected", active, selected.size());
    ui::PushItemWidth(-1);
    std::string group;
    bool expanded = true;
    n->reflect([&](const char* label, auto& value) {
        using T = std::decay_t<decltype(value)>;
        std::string_view field = label;
        if (field == "position")
            group = "Transform";
        if (field == "color")
            group = "Material";
        if (field == "clip")
            group = "Animation";
        if (field == "body")
            group = "Rigid body";
        if (field == "script")
            group = "Script";
        if (field == "sound")
            group = "Audio source";
        if (field == "prefab")
            group = "Prefab";
        if (!group.empty()) {
            expanded = ui::CollapsingHeader(
                group.c_str(),
                group == "Transform" || group == "Material" ? ImGuiTreeNodeFlags_DefaultOpen : 0);
            group.clear();
        }
        if (!expanded)
            return;
        ui::PushID(label);
        ui::TextDisabled("%s", label);
        auto old = value;
        bool changed = false;
        if constexpr (std::is_same_v<T, vec3>) {
            if (field == "color")
                changed =
                    ui::ColorEdit3("##value", value_ptr(value),
                                   ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
            else
                changed = ui::DragFloat3("##value", value_ptr(value),
                                         field == "rotation" ? .5f : .02f, 0, 0, "%.2f");
            if (field == "scale")
                value = max(value, vec3(.001f));
        } else if constexpr (std::is_same_v<T, int>) {
            if (field == "shape")
                changed = ui::Combo("##value", &value, shapes, 8);
            else
                changed = ui::DragInt("##value", &value, .1f, 0, 100);
        } else if constexpr (std::is_same_v<T, bool>)
            changed = ui::Checkbox("##value", &value);
        else if constexpr (std::is_same_v<T, float>) {
            if (field == "lodDistance")
                changed = ui::DragFloat("##value", &value, .2f, 1, 500);
            else
                changed = ui::SliderFloat("##value", &value, 0,
                                          (field == "emission" || field == "speed") ? 10.f : 1.f);
        } else if constexpr (std::is_same_v<T, std::string>) {
            if (field == "script") {
                if (ui::BeginCombo("##value", value.empty() ? "None" : value.c_str())) {
                    if (ui::Selectable("None")) {
                        value.clear();
                        changed = true;
                    }
                    for (auto& [name, entry] : app.scripts.registry)
                        if (ui::Selectable(name.c_str(), name == value)) {
                            value = name;
                            changed = true;
                        }
                    ui::EndCombo();
                }
            } else {
                changed = ui::InputText("##value", &value);
                if (field != "name" && ui::BeginDragDropTarget()) {
                    if (auto payload = ui::AcceptDragDropPayload("ASSET")) {
                        value = static_cast<const char*>(payload->Data);
                        changed = true;
                    }
                    ui::EndDragDropTarget();
                }
            }
        }
        if (changed) {
            auto edited = value;
            value = old;
            if (!ui::IsItemActive() || !ui::IsItemDeactivatedAfterEdit()) {
                if (!editing || editing != ui::GetItemID())
                    checkpoint();
                editing = ui::IsItemActive() ? ui::GetItemID() : 0;
            }
            for (auto id : selected)
                scene.nodes.at(id).reflect([&](const char* name, auto& other) {
                    if constexpr (std::is_same_v<T, std::decay_t<decltype(other)>>)
                        if (field == name)
                            other = edited;
                });
        }
        ui::PopID();
    });
    if (!ui::IsAnyItemActive())
        editing = 0;
    if (ui::Button("+ Add component", {-1, 0}))
        ui::OpenPopup("Components");
    if (ui::BeginPopup("Components")) {
        ui::InputTextWithHint("##filter", "Find component", &component);
        auto add = [&](std::string name, auto apply) {
            if (name.find(component) != std::string::npos && ui::Selectable(name.c_str())) {
                checkpoint();
                for (auto id : selected)
                    apply(scene.nodes.at(id));
            }
        };
        add("Rigid body", [](Node& m) { m.body = m.dynamic = true; });
        add("Remove rigid body", [](Node& m) { m.body = m.dynamic = m.trigger = false; });
        add("Remove script", [](Node& m) { m.script.clear(); });
        add("Remove audio", [](Node& m) { m.sound.clear(); });
        for (auto& [name, e] : app.scripts.registry)
            add(name, [&](Node& m) { m.script = name; });
        ui::EndPopup();
    }
    ui::PopItemWidth();
    ui::EndDisabled();
    ui::End();
}
} // namespace nx
