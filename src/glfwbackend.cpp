#include "glfwbackend.h"

#include <cfloat>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <cstdlib>

namespace {

ImGuiKey toImGuiKey(int key)
{
    switch (key) {
    case GLFW_KEY_TAB: return ImGuiKey_Tab;
    case GLFW_KEY_LEFT: return ImGuiKey_LeftArrow;
    case GLFW_KEY_RIGHT: return ImGuiKey_RightArrow;
    case GLFW_KEY_UP: return ImGuiKey_UpArrow;
    case GLFW_KEY_DOWN: return ImGuiKey_DownArrow;
    case GLFW_KEY_PAGE_UP: return ImGuiKey_PageUp;
    case GLFW_KEY_PAGE_DOWN: return ImGuiKey_PageDown;
    case GLFW_KEY_HOME: return ImGuiKey_Home;
    case GLFW_KEY_END: return ImGuiKey_End;
    case GLFW_KEY_INSERT: return ImGuiKey_Insert;
    case GLFW_KEY_DELETE: return ImGuiKey_Delete;
    case GLFW_KEY_BACKSPACE: return ImGuiKey_Backspace;
    case GLFW_KEY_SPACE: return ImGuiKey_Space;
    case GLFW_KEY_ENTER: return ImGuiKey_Enter;
    case GLFW_KEY_ESCAPE: return ImGuiKey_Escape;
    case GLFW_KEY_APOSTROPHE: return ImGuiKey_Apostrophe;
    case GLFW_KEY_COMMA: return ImGuiKey_Comma;
    case GLFW_KEY_MINUS: return ImGuiKey_Minus;
    case GLFW_KEY_PERIOD: return ImGuiKey_Period;
    case GLFW_KEY_SLASH: return ImGuiKey_Slash;
    case GLFW_KEY_SEMICOLON: return ImGuiKey_Semicolon;
    case GLFW_KEY_EQUAL: return ImGuiKey_Equal;
    case GLFW_KEY_LEFT_BRACKET: return ImGuiKey_LeftBracket;
    case GLFW_KEY_BACKSLASH: return ImGuiKey_Backslash;
    case GLFW_KEY_RIGHT_BRACKET: return ImGuiKey_RightBracket;
    case GLFW_KEY_GRAVE_ACCENT: return ImGuiKey_GraveAccent;
    case GLFW_KEY_CAPS_LOCK: return ImGuiKey_CapsLock;
    case GLFW_KEY_SCROLL_LOCK: return ImGuiKey_ScrollLock;
    case GLFW_KEY_NUM_LOCK: return ImGuiKey_NumLock;
    case GLFW_KEY_PRINT_SCREEN: return ImGuiKey_PrintScreen;
    case GLFW_KEY_PAUSE: return ImGuiKey_Pause;
    case GLFW_KEY_KP_0: return ImGuiKey_Keypad0;
    case GLFW_KEY_KP_1: return ImGuiKey_Keypad1;
    case GLFW_KEY_KP_2: return ImGuiKey_Keypad2;
    case GLFW_KEY_KP_3: return ImGuiKey_Keypad3;
    case GLFW_KEY_KP_4: return ImGuiKey_Keypad4;
    case GLFW_KEY_KP_5: return ImGuiKey_Keypad5;
    case GLFW_KEY_KP_6: return ImGuiKey_Keypad6;
    case GLFW_KEY_KP_7: return ImGuiKey_Keypad7;
    case GLFW_KEY_KP_8: return ImGuiKey_Keypad8;
    case GLFW_KEY_KP_9: return ImGuiKey_Keypad9;
    case GLFW_KEY_KP_DECIMAL: return ImGuiKey_KeypadDecimal;
    case GLFW_KEY_KP_DIVIDE: return ImGuiKey_KeypadDivide;
    case GLFW_KEY_KP_MULTIPLY: return ImGuiKey_KeypadMultiply;
    case GLFW_KEY_KP_SUBTRACT: return ImGuiKey_KeypadSubtract;
    case GLFW_KEY_KP_ADD: return ImGuiKey_KeypadAdd;
    case GLFW_KEY_KP_ENTER: return ImGuiKey_KeypadEnter;
    case GLFW_KEY_KP_EQUAL: return ImGuiKey_KeypadEqual;
    case GLFW_KEY_LEFT_SHIFT: return ImGuiKey_LeftShift;
    case GLFW_KEY_LEFT_CONTROL: return ImGuiKey_LeftCtrl;
    case GLFW_KEY_LEFT_ALT: return ImGuiKey_LeftAlt;
    case GLFW_KEY_LEFT_SUPER: return ImGuiKey_LeftSuper;
    case GLFW_KEY_RIGHT_SHIFT: return ImGuiKey_RightShift;
    case GLFW_KEY_RIGHT_CONTROL: return ImGuiKey_RightCtrl;
    case GLFW_KEY_RIGHT_ALT: return ImGuiKey_RightAlt;
    case GLFW_KEY_RIGHT_SUPER: return ImGuiKey_RightSuper;
    case GLFW_KEY_MENU: return ImGuiKey_Menu;
    default: break;
    }
    if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9) return static_cast<ImGuiKey>(ImGuiKey_0 + (key - GLFW_KEY_0));
    if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z) return static_cast<ImGuiKey>(ImGuiKey_A + (key - GLFW_KEY_A));
    if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F24) return static_cast<ImGuiKey>(ImGuiKey_F1 + (key - GLFW_KEY_F1));
    return ImGuiKey_None;
}

void updateKeyMods(GLFWwindow* window)
{
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Shift, (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Alt, (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Super, (glfwGetKey(window, GLFW_KEY_LEFT_SUPER) == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_SUPER) == GLFW_PRESS));
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    (void)mods;
    updateKeyMods(window);
    if (button >= 0 && button < ImGuiMouseButton_COUNT) {
        ImGui::GetIO().AddMouseButtonEvent(button, action == GLFW_PRESS);
    }
}

void scrollCallback(GLFWwindow*, double xoffset, double yoffset)
{
    ImGui::GetIO().AddMouseWheelEvent(static_cast<float>(xoffset), static_cast<float>(yoffset));
}

void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    (void)scancode;
    (void)mods;
    if (action != GLFW_PRESS && action != GLFW_RELEASE) return;

    updateKeyMods(window);
    const ImGuiKey imgui_key = toImGuiKey(key);
    if (imgui_key != ImGuiKey_None) {
        ImGui::GetIO().AddKeyEvent(imgui_key, action == GLFW_PRESS);
    }
}

void charCallback(GLFWwindow*, unsigned int c)
{
    ImGui::GetIO().AddInputCharacter(c);
}

void cursorPosCallback(GLFWwindow* window, double x, double y)
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        int window_x = 0;
        int window_y = 0;
        glfwGetWindowPos(window, &window_x, &window_y);
        x += window_x;
        y += window_y;
    }
    io.AddMousePosEvent(static_cast<float>(x), static_cast<float>(y));
}

void installCallbacks(GLFWwindow* window)
{
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetCharCallback(window, charCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
}

struct ViewportData {
    GLFWwindow* window = nullptr;
    bool owned = false;
};

void platformCreateWindow(ImGuiViewport* viewport)
{
    auto* data = IM_NEW(ViewportData)();
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_DECORATED, (viewport->Flags & ImGuiViewportFlags_NoDecoration) ? GLFW_FALSE : GLFW_TRUE);
    glfwWindowHint(GLFW_FLOATING, (viewport->Flags & ImGuiViewportFlags_TopMost) ? GLFW_TRUE : GLFW_FALSE);

    data->window = glfwCreateWindow(static_cast<int>(viewport->Size.x), static_cast<int>(viewport->Size.y), "No Title", nullptr, nullptr);
    data->owned = true;
    viewport->PlatformUserData = data;
    viewport->PlatformHandle = data->window;
    glfwSetWindowPos(data->window, static_cast<int>(viewport->Pos.x), static_cast<int>(viewport->Pos.y));
    installCallbacks(data->window);
}

void platformDestroyWindow(ImGuiViewport* viewport)
{
    auto* data = static_cast<ViewportData*>(viewport->PlatformUserData);
    if (data) {
        if (data->owned && data->window) glfwDestroyWindow(data->window);
        IM_DELETE(data);
    }
    viewport->PlatformUserData = nullptr;
    viewport->PlatformHandle = nullptr;
}

void platformShowWindow(ImGuiViewport* viewport)
{
    glfwShowWindow(static_cast<GLFWwindow*>(viewport->PlatformHandle));
}

ImVec2 platformGetWindowPos(ImGuiViewport* viewport)
{
    int x = 0;
    int y = 0;
    glfwGetWindowPos(static_cast<GLFWwindow*>(viewport->PlatformHandle), &x, &y);
    return ImVec2(static_cast<float>(x), static_cast<float>(y));
}

void platformSetWindowPos(ImGuiViewport* viewport, ImVec2 pos)
{
    glfwSetWindowPos(static_cast<GLFWwindow*>(viewport->PlatformHandle), static_cast<int>(pos.x), static_cast<int>(pos.y));
}

ImVec2 platformGetWindowSize(ImGuiViewport* viewport)
{
    int w = 0;
    int h = 0;
    glfwGetWindowSize(static_cast<GLFWwindow*>(viewport->PlatformHandle), &w, &h);
    return ImVec2(static_cast<float>(w), static_cast<float>(h));
}

void platformSetWindowSize(ImGuiViewport* viewport, ImVec2 size)
{
    glfwSetWindowSize(static_cast<GLFWwindow*>(viewport->PlatformHandle), static_cast<int>(size.x), static_cast<int>(size.y));
}

void platformSetWindowTitle(ImGuiViewport* viewport, const char* title)
{
    glfwSetWindowTitle(static_cast<GLFWwindow*>(viewport->PlatformHandle), title);
}

void platformSetWindowFocus(ImGuiViewport* viewport)
{
    glfwFocusWindow(static_cast<GLFWwindow*>(viewport->PlatformHandle));
}

bool platformGetWindowFocus(ImGuiViewport* viewport)
{
    return glfwGetWindowAttrib(static_cast<GLFWwindow*>(viewport->PlatformHandle), GLFW_FOCUSED) != 0;
}

bool platformGetWindowMinimized(ImGuiViewport* viewport)
{
    return glfwGetWindowAttrib(static_cast<GLFWwindow*>(viewport->PlatformHandle), GLFW_ICONIFIED) != 0;
}

void platformSetWindowAlpha(ImGuiViewport* viewport, float alpha)
{
    glfwSetWindowOpacity(static_cast<GLFWwindow*>(viewport->PlatformHandle), alpha);
}

void updateMonitors()
{
    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    platform_io.Monitors.resize(0);

    int count = 0;
    GLFWmonitor** monitors = glfwGetMonitors(&count);
    for (int i = 0; i < count; ++i) {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        glfwGetMonitorWorkarea(monitors[i], &x, &y, &width, &height);
        if (width <= 0 || height <= 0) {
            const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
            if (!mode) continue;
            glfwGetMonitorPos(monitors[i], &x, &y);
            width = mode->width;
            height = mode->height;
        }

        float x_scale = 1.0f;
        float y_scale = 1.0f;
        glfwGetMonitorContentScale(monitors[i], &x_scale, &y_scale);

        ImGuiPlatformMonitor monitor;
        monitor.MainPos = ImVec2(static_cast<float>(x), static_cast<float>(y));
        monitor.MainSize = ImVec2(static_cast<float>(width), static_cast<float>(height));
        monitor.WorkPos = monitor.MainPos;
        monitor.WorkSize = monitor.MainSize;
        monitor.DpiScale = x_scale > 0.0f ? x_scale : 1.0f;
        monitor.PlatformHandle = monitors[i];
        platform_io.Monitors.push_back(monitor);
    }
}

}

void GlfwBackend::init(GLFWwindow* window)
{
    window_ = window;
    last_time_ = glfwGetTime();

    ImGuiIO& io = ImGui::GetIO();
    io.BackendPlatformName = "vkimgui_glfwbackend";
    io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors | ImGuiBackendFlags_PlatformHasViewports;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    auto* data = IM_NEW(ViewportData)();
    data->window = window_;
    data->owned = false;
    ImGuiViewport* main_viewport = ImGui::GetMainViewport();
    main_viewport->PlatformUserData = data;
    main_viewport->PlatformHandle = window_;

    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    platform_io.Platform_CreateWindow = platformCreateWindow;
    platform_io.Platform_DestroyWindow = platformDestroyWindow;
    platform_io.Platform_ShowWindow = platformShowWindow;
    platform_io.Platform_SetWindowPos = platformSetWindowPos;
    platform_io.Platform_GetWindowPos = platformGetWindowPos;
    platform_io.Platform_SetWindowSize = platformSetWindowSize;
    platform_io.Platform_GetWindowSize = platformGetWindowSize;
    platform_io.Platform_SetWindowTitle = platformSetWindowTitle;
    platform_io.Platform_SetWindowFocus = platformSetWindowFocus;
    platform_io.Platform_GetWindowFocus = platformGetWindowFocus;
    platform_io.Platform_GetWindowMinimized = platformGetWindowMinimized;
    platform_io.Platform_SetWindowAlpha = platformSetWindowAlpha;
    updateMonitors();

    installCallbacks(window_);
}

void GlfwBackend::shutdown()
{
    if (!window_) return;
    glfwSetMouseButtonCallback(window_, nullptr);
    glfwSetScrollCallback(window_, nullptr);
    glfwSetKeyCallback(window_, nullptr);
    glfwSetCharCallback(window_, nullptr);
    glfwSetCursorPosCallback(window_, nullptr);
    ImGui::GetIO().BackendPlatformName = nullptr;
    ImGui::DestroyPlatformWindows();
    ImGui::GetIO().BackendFlags &= ~ImGuiBackendFlags_PlatformHasViewports;
    window_ = nullptr;
}

void GlfwBackend::newFrame()
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) updateMonitors();

    int width = 0;
    int height = 0;
    int fb_width = 0;
    int fb_height = 0;
    glfwGetWindowSize(window_, &width, &height);
    glfwGetFramebufferSize(window_, &fb_width, &fb_height);
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    io.DisplayFramebufferScale = ImVec2(
        width > 0 ? static_cast<float>(fb_width) / static_cast<float>(width) : 1.0f,
        height > 0 ? static_cast<float>(fb_height) / static_cast<float>(height) : 1.0f);

    const double now = glfwGetTime();
    io.DeltaTime = last_time_ > 0.0 ? static_cast<float>(now - last_time_) : 1.0f / 60.0f;
    last_time_ = now;

    if (!(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) && glfwGetWindowAttrib(window_, GLFW_FOCUSED)) {
        double mouse_x = 0.0;
        double mouse_y = 0.0;
        glfwGetCursorPos(window_, &mouse_x, &mouse_y);
        io.AddMousePosEvent(static_cast<float>(mouse_x), static_cast<float>(mouse_y));
    } else if (!(io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)) {
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
    }

    if ((io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange) == 0) {
        glfwSetInputMode(window_, GLFW_CURSOR, io.MouseDrawCursor ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
    }
}
