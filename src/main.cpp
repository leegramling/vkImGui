#include "glfwbackend.h"
#include "imguicontext.h"
#include "renderwindow.h"

#include <GLFW/glfw3.h>
#include <exception>
#include <imgui.h>
#include <iostream>

int main()
{
    RenderWindow window;
    ImGuiContextLayer imgui;
    GlfwBackend glfw_backend;

    try {
        window.init();
        imgui.init(window.imguiConfig());
        glfw_backend.init(window.window());

        while (!window.shouldClose()) {
            glfwPollEvents();
            glfw_backend.newFrame();
            imgui.newFrame();

            if (ImGui::BeginMainMenuBar()) {
                if (ImGui::BeginMenu("File")) {
                    if (ImGui::MenuItem("Exit")) {
                        glfwSetWindowShouldClose(window.window(), GLFW_TRUE);
                    }
                    ImGui::EndMenu();
                }
                ImGui::EndMainMenuBar();
            }

            ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

            ImGui::SetNextWindowSize(ImVec2(260.0f, 140.0f), ImGuiCond_FirstUseEver);
            ImGui::Begin("Panel A");
            ImGui::Button("Button A");
            ImGui::End();

            ImGui::SetNextWindowSize(ImVec2(260.0f, 140.0f), ImGuiCond_FirstUseEver);
            ImGui::Begin("Panel B");
            ImGui::Button("Button B");
            ImGui::End();

            ImGui::Render();
            window.draw(imgui);
            imgui.renderPlatformWindows();
        }

        window.waitIdle();
        glfw_backend.shutdown();
        imgui.shutdown();
        window.shutdown();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        glfw_backend.shutdown();
        imgui.shutdown();
        window.shutdown();
        return 1;
    }

    return 0;
}
