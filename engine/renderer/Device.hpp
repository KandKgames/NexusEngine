#pragma once
#include "scene/Scene.hpp"
#include <imgui.h>
#include <memory>
#include <fstream>
#include <iostream>
struct GLFWwindow;
namespace nx {
using Packet = std::vector<vec4>;
inline constexpr int maxWidth = 1600, maxHeight = 1000;
inline constexpr size_t frameBytes = (maxWidth * maxHeight * 3 + 3 * 256 * 256) * 16;
inline constexpr size_t capacity = 32 << 20;
inline std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
struct Device {
    GLFWwindow* window{};
    std::string error;
    virtual ~Device() = default;
    virtual const char* name() const = 0;
    virtual void begin() = 0;
    virtual ImTextureID draw(const Packet&, int, int) = 0;
    virtual void present() = 0;
    virtual bool reload() = 0;
};
std::unique_ptr<Device> vulkan(bool hidden);
std::unique_ptr<Device> openGL(bool hidden);
GLFWwindow* makeWindow(bool gl, bool hidden);
} // namespace nx
