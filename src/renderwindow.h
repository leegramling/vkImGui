#pragma once

#include "imguicontext.h"

#include <VkBootstrap.h>
#include <vector>
#include <vulkan/vulkan.h>

struct GLFWwindow;

class RenderWindow {
public:
    RenderWindow() = default;
    RenderWindow(const RenderWindow&) = delete;
    RenderWindow& operator=(const RenderWindow&) = delete;

    void init();
    void shutdown();
    bool shouldClose() const;
    void draw(ImGuiContextLayer& imgui);
    void waitIdle() const;

    GLFWwindow* window() const { return window_; }
    ImGuiVulkanConfig imguiConfig() const;

private:
    static constexpr int kMaxFramesInFlight = 2;

    void createWindow();
    void createInstance();
    void createDevice();
    void createSwapchain();
    void createRenderPass();
    void createTrianglePipeline();
    void createFramebuffers();
    void createCommandPool();
    void createCommandBuffers();
    void createSyncObjects();
    void recordCommandBuffer(VkCommandBuffer command_buffer, uint32_t image_index, ImGuiContextLayer& imgui);
    void recreateSwapchain();
    void cleanupSwapchain();
    VkShaderModule createShaderModule(const char* path) const;

    GLFWwindow* window_ = nullptr;
    vkb::Instance instance_{};
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    vkb::PhysicalDevice physical_device_{};
    vkb::Device device_{};
    vkb::Swapchain swapchain_{};
    VkFormat swapchain_format_ = VK_FORMAT_UNDEFINED;
    VkExtent2D swapchain_extent_{};
    VkQueue graphics_queue_ = VK_NULL_HANDLE;
    VkQueue present_queue_ = VK_NULL_HANDLE;
    uint32_t graphics_queue_family_ = 0;

    std::vector<VkImage> swapchain_images_;
    std::vector<VkImageView> swapchain_image_views_;
    std::vector<VkFramebuffer> framebuffers_;
    VkRenderPass render_pass_ = VK_NULL_HANDLE;
    VkPipelineLayout triangle_pipeline_layout_ = VK_NULL_HANDLE;
    VkPipeline triangle_pipeline_ = VK_NULL_HANDLE;
    VkCommandPool command_pool_ = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> command_buffers_;
    std::vector<VkSemaphore> image_available_;
    std::vector<VkSemaphore> render_finished_;
    std::vector<VkFence> in_flight_;
    std::vector<VkFence> image_in_flight_;
    size_t current_frame_ = 0;
    bool framebuffer_resized_ = false;
};
