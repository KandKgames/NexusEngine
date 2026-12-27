#include "renderer/Device.hpp"
#include <glad/gl.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/glfw/deps/stb_image_write.h"
#include <cstdlib>
#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
namespace nx {
GLFWwindow* makeWindow(bool gl, bool hidden) {
    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_VISIBLE, !hidden);
    if (gl) {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    } else
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    return glfwCreateWindow(1280, 800, "Nexus Engine", nullptr, nullptr);
}
struct GL final : Device {
    GLuint program[4]{}, buffers[2]{}, texture{};
    bool initialized{};
    const char* name() const override { return "OpenGL 4.3"; }
    bool init(bool hidden) {
        window = makeWindow(true, hidden);
        if (!window)
            return false;
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);
        if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress) || !GLAD_GL_VERSION_4_3)
            return false;
        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 430");
        initialized = true;
        glGenBuffers(2, buffers);
        for (int i = 0; i < 2; ++i) {
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers[i]);
            glBufferData(GL_SHADER_STORAGE_BUFFER, i ? frameBytes : capacity, nullptr,
                         GL_DYNAMIC_COPY);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, i, buffers[i]);
        }
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, maxWidth, maxHeight);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        return reload();
    }
    bool reload() override {
        GLuint next[4]{};
        for (int i = 0; i < 4; ++i) {
            auto code = read(i == 3 ? "assets/post.comp" : "assets/lighting.comp");
            if (i < 2)
                code.insert(code.find('\n') + 1,
                            i == 0 ? "#define SHADOW_PASS\n" : "#define GEOMETRY_PASS\n");
            const char* src = code.c_str();
            auto shader = glCreateShader(GL_COMPUTE_SHADER);
            glShaderSource(shader, 1, &src, nullptr);
            glCompileShader(shader);
            GLint ok;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            char msg[2048]{};
            if (ok) {
                next[i] = glCreateProgram();
                glAttachShader(next[i], shader);
                glLinkProgram(next[i]);
                glGetProgramiv(next[i], GL_LINK_STATUS, &ok);
                if (!ok)
                    glGetProgramInfoLog(next[i], sizeof msg, nullptr, msg);
            } else
                glGetShaderInfoLog(shader, sizeof msg, nullptr, msg);
            glDeleteShader(shader);
            if (!ok) {
                error = msg;
                for (auto id : next)
                    if (id)
                        glDeleteProgram(id);
                return false;
            }
        }
        for (int i = 0; i < 4; i++) {
            if (program[i])
                glDeleteProgram(program[i]);
            program[i] = next[i];
        }
        error.clear();
        return true;
    }
    void begin() override {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
    }
    ImTextureID draw(const Packet& data, int w, int h) override {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers[0]);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, data.size() * 16, data.data());
        glBindImageTexture(2, texture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
        for (int i = 0; i < 4; i++) {
            if (i == 0 && data[4].w < 1.5f)
                continue;
            glUseProgram(program[i]);
            glDispatchCompute(i ? (w + 7) / 8 : 96, i ? (h + 7) / 8 : 32, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
        }
        glUseProgram(0);
        return texture;
    }
    void present() override {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(.06, .07, .09, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (const char* path = std::getenv("NEXUS_CAPTURE"); path && ImGui::GetFrameCount() == 8) {
            std::vector<unsigned char> pixels(size_t(w) * h * 4);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            stbi_flip_vertically_on_write(1);
            stbi_write_png(path, w, h, 4, pixels.data(), 4 * w);
        }
        glfwSwapBuffers(window);
    }
    ~GL() {
        if (initialized) {
            glDeleteBuffers(2, buffers);
            glDeleteTextures(1, &texture);
            for (auto p : program)
                if (p)
                    glDeleteProgram(p);
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
        }
        if (window)
            glfwDestroyWindow(window);
    }
};
std::unique_ptr<Device> openGL(bool hidden) {
    auto d = std::make_unique<GL>();
    if (d->init(hidden))
        return d;
    std::cerr << d->error;
    return {};
}
} // namespace nx
