#pragma once
struct GLFWwindow;
namespace nexus {
/// Owns the sole GLFW session. Construct and destroy on the main thread.
class Window {
    GLFWwindow* handle{};
    bool initialized{};

  public:
    Window();
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    explicit operator bool() const { return handle != nullptr; }
    bool poll();
    void title(const char* name);
};
} // namespace nexus
