#include "platform/Studio.hpp"
int main(int argc, char** argv) {
    return nx::run(argc, argv, false, [](nx::Studio& app, float) {
        auto& scene = app.game->scene;
        nx::View view;
        view.game(scene);
        auto size = ImGui::GetIO().DisplaySize;
        auto image = app.render(scene, view, size);
        ImGui::GetBackgroundDrawList()->AddImage(image, {0, 0}, size, {0, 0}, app.uv);
    });
}
