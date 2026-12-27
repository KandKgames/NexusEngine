#pragma once
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <array>
namespace nx {
struct Input {
    enum Context { Editor, Game, UI };
    enum Action { Left, Right, Forward, Back, Jump, Count };
    std::array<int, Count> keys{GLFW_KEY_A, GLFW_KEY_D, GLFW_KEY_W, GLFW_KEY_S, GLFW_KEY_SPACE};
    glm::vec2 movement{}, mouse{};
    bool jump{};
    void poll(GLFWwindow* w, Context context) {
        movement = {};
        jump = false;
        double x, y;
        glfwGetCursorPos(w, &x, &y);
        mouse = {float(x), float(y)};
        if (context == UI || !glfwGetWindowAttrib(w, GLFW_FOCUSED))
            return;
        auto down = [&](Action a) { return glfwGetKey(w, keys[a]) == GLFW_PRESS; };
        movement = {float(down(Right) - down(Left)), float(down(Back) - down(Forward))};
        jump = down(Jump);
        GLFWgamepadstate state{};
        if (context == Game && glfwGetGamepadState(GLFW_JOYSTICK_1, &state)) {
            glm::vec2 stick{state.axes[0], state.axes[1]};
            if (glm::length(stick) > .16f)
                movement += stick;
            jump |= state.buttons[GLFW_GAMEPAD_BUTTON_A] == GLFW_PRESS;
        }
        if (glm::length(movement) > 1)
            movement = glm::normalize(movement);
    }
};
} // namespace nx
