#include "glfwbackend.h"
#include "imguicontext.h"
#include "renderwindow.h"

#include <GLFW/glfw3.h>
#include <cassert>
#include <exception>
#include <imgui.h>
#include <imgui_internal.h>
#include <iostream>

namespace {

enum class DockingViewportTestPhase {
    AfterWindows,
    AfterPlatformRender,
};

struct DockingViewportTestSnapshot {
    bool valid = false;
    int dock_window_count = 0;
    bool dock_node_visible = false;
    bool dock_node_has_tab_bar = false;
    ImGuiDockNodeState dock_node_state = ImGuiDockNodeState_Unknown;
    bool dock_node_has_host_window = false;
    bool platform_window_created = false;
    bool has_platform_handle = false;
    bool has_platform_user_data = false;
    bool has_renderer_user_data = false;
    bool has_draw_data = false;
    bool has_draw_lists = false;
    bool has_vertices = false;
};

void DebugAssertPanelDockingViewportState(DockingViewportTestPhase phase)
{
    static bool saw_internal_docked_pair = false;
    static DockingViewportTestSnapshot good_external_baseline;
    static ImGuiID external_viewport_id = 0;
    static int external_stable_frames = 0;
    static bool reported_waiting_for_internal = false;

    ImGuiContext& g = *GImGui;
    ImGuiWindow* panel_a = ImGui::FindWindowByName("Panel A");
    ImGuiWindow* panel_b = ImGui::FindWindowByName("Panel B");
    if (!panel_a || !panel_b || !panel_a->WasActive || !panel_b->WasActive) return;

    ImGuiDockNode* dock_node = panel_a->DockNode;
    const bool panels_share_dock_node = dock_node && dock_node == panel_b->DockNode;
    const bool panels_are_docked = panel_a->DockIsActive && panel_b->DockIsActive && panels_share_dock_node;
    if (!panels_are_docked) {
        external_viewport_id = 0;
        external_stable_frames = 0;
        return;
    }

    ImGuiViewportP* viewport = panel_a->Viewport;
    assert(viewport != nullptr);
    assert(viewport == panel_b->Viewport);

    const bool internal = viewport->ID == ImGui::GetMainViewport()->ID;
    const bool external = !internal;

    if (phase == DockingViewportTestPhase::AfterWindows) {
        if (internal) {
            saw_internal_docked_pair = true;
            external_viewport_id = 0;
            external_stable_frames = 0;
        } else if (external) {
            external_stable_frames = (external_viewport_id == viewport->ID) ? external_stable_frames + 1 : 1;
            external_viewport_id = viewport->ID;

            if (!saw_internal_docked_pair) {
                if (!reported_waiting_for_internal) {
                    std::cerr << "Docking viewport test is waiting for A/B to be docked internally before capturing an external baseline.\n";
                    reported_waiting_for_internal = true;
                }
                return;
            }
        }
        return;
    }

    if (phase == DockingViewportTestPhase::AfterPlatformRender && external && external_stable_frames > 2) {
        if (!saw_internal_docked_pair) return;

        DockingViewportTestSnapshot current;
        current.valid = true;
        current.dock_window_count = dock_node->Windows.Size;
        current.dock_node_visible = dock_node->IsVisible;
        current.dock_node_has_tab_bar = dock_node->TabBar != nullptr;
        current.dock_node_state = dock_node->State;
        current.dock_node_has_host_window = dock_node->HostWindow != nullptr;
        current.platform_window_created = viewport->PlatformWindowCreated;
        current.has_platform_handle = viewport->PlatformHandle != nullptr;
        current.has_platform_user_data = viewport->PlatformUserData != nullptr;
        current.has_renderer_user_data = viewport->RendererUserData != nullptr;
        current.has_draw_data = viewport->DrawData != nullptr;
        current.has_draw_lists = viewport->DrawData && viewport->DrawData->CmdListsCount > 0;
        current.has_vertices = viewport->DrawData && viewport->DrawData->TotalVtxCount > 0;

        const bool current_is_fully_renderable = current.dock_node_has_host_window &&
            current.dock_node_state == ImGuiDockNodeState_HostWindowVisible &&
            dock_node->LastFrameActive >= g.FrameCount - 1 &&
            viewport->LastFrameActive >= g.FrameCount - 1 &&
            current.platform_window_created &&
            current.has_platform_handle &&
            current.has_platform_user_data &&
            current.has_renderer_user_data &&
            current.has_draw_data &&
            current.has_draw_lists &&
            current.has_vertices &&
            viewport->LastRendererSize.x == viewport->Size.x &&
            viewport->LastRendererSize.y == viewport->Size.y;

        if (!good_external_baseline.valid) {
            if (!current_is_fully_renderable) return;
            good_external_baseline = current;
            std::cerr << "Captured known-good external A/B docking viewport baseline from internal-to-external transition.\n";
            return;
        }

        assert(current_is_fully_renderable);
        assert(current.dock_window_count == good_external_baseline.dock_window_count);
        assert(current.dock_node_visible == good_external_baseline.dock_node_visible);
        assert(current.dock_node_has_tab_bar == good_external_baseline.dock_node_has_tab_bar);
        assert(current.dock_node_state == good_external_baseline.dock_node_state);
        assert(current.dock_node_has_host_window == good_external_baseline.dock_node_has_host_window);
        assert(current.platform_window_created == good_external_baseline.platform_window_created);
        assert(current.has_platform_handle == good_external_baseline.has_platform_handle);
        assert(current.has_platform_user_data == good_external_baseline.has_platform_user_data);
        assert(current.has_renderer_user_data == good_external_baseline.has_renderer_user_data);
        assert(current.has_draw_data == good_external_baseline.has_draw_data);
        assert(current.has_draw_lists == good_external_baseline.has_draw_lists);
        assert(current.has_vertices == good_external_baseline.has_vertices);
        assert(viewport->LastRendererSize.x == viewport->Size.x);
        assert(viewport->LastRendererSize.y == viewport->Size.y);
    }
}

}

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

            DebugAssertPanelDockingViewportState(DockingViewportTestPhase::AfterWindows);

            ImGui::Render();
            window.draw(imgui);
            imgui.renderPlatformWindows();
            DebugAssertPanelDockingViewportState(DockingViewportTestPhase::AfterPlatformRender);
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
