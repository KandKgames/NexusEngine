#include "platform/Window.hpp"
#include <GLFW/glfw3.h>
#include <cstdio>
namespace nexus {
Window::Window() {
    glfwSetErrorCallback([](int code, const char* message) {
        std::fprintf(stderr, "GLFW %d: %s\n", code, message);
    });
    initialized = glfwInit() == GLFW_TRUE;
    if (!initialized)
        return;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    handle = glfwCreateWindow(960, 540, "Nexus Engine", nullptr, nullptr);
}
Window::~Window() {
    if (handle)
        glfwDestroyWindow(handle);
    if (initialized)
        glfwTerminate();
    glfwSetErrorCallback(nullptr);
}
bool Window::poll() {
    glfwWaitEventsTimeout(1.0 / 120);
    return !glfwWindowShouldClose(handle) && glfwGetKey(handle, GLFW_KEY_ESCAPE) != GLFW_PRESS;
}
void Window::title(const char* name) { glfwSetWindowTitle(handle, name); }
} // namespace nexus
