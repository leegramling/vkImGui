#pragma once

struct GLFWwindow;

class GlfwBackend {
public:
    GlfwBackend() = default;
    GlfwBackend(const GlfwBackend&) = delete;
    GlfwBackend& operator=(const GlfwBackend&) = delete;

    void init(GLFWwindow* window);
    void shutdown();
    void newFrame();

private:
    GLFWwindow* window_ = nullptr;
    double last_time_ = 0.0;
};
