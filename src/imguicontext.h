#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

struct ImDrawData;

struct ImGuiVulkanConfig {
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical_device = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphics_queue = VK_NULL_HANDLE;
    VkQueue present_queue = VK_NULL_HANDLE;
    uint32_t graphics_queue_family = 0;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkRenderPass render_pass = VK_NULL_HANDLE;
    VkFormat surface_format = VK_FORMAT_UNDEFINED;
    VkColorSpaceKHR color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    uint32_t frame_count = 0;
};

class ImGuiContextLayer {
public:
    ImGuiContextLayer() = default;
    ImGuiContextLayer(const ImGuiContextLayer&) = delete;
    ImGuiContextLayer& operator=(const ImGuiContextLayer&) = delete;

    void init(const ImGuiVulkanConfig& config);
    void shutdown();
    void newFrame();
    void render(VkCommandBuffer command_buffer, ImDrawData* draw_data, uint32_t frame_index);
    void renderPlatformWindows();
    const ImGuiVulkanConfig& vulkan() const { return config_; }

private:
    struct FrameBuffers {
        VkBuffer vertex_buffer = VK_NULL_HANDLE;
        VkDeviceMemory vertex_memory = VK_NULL_HANDLE;
        VkDeviceSize vertex_size = 0;
        VkBuffer index_buffer = VK_NULL_HANDLE;
        VkDeviceMemory index_memory = VK_NULL_HANDLE;
        VkDeviceSize index_size = 0;
    };

    uint32_t findMemoryType(uint32_t type_filter, VkMemoryPropertyFlags properties) const;
    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& memory) const;
    void uploadFonts();
    void createPipeline();
    void destroyFrameBuffers();

    ImGuiVulkanConfig config_{};
    std::vector<FrameBuffers> frames_;
    VkDescriptorPool descriptor_pool_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptor_set_layout_ = VK_NULL_HANDLE;
    VkDescriptorSet descriptor_set_ = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
    VkSampler font_sampler_ = VK_NULL_HANDLE;
    VkImage font_image_ = VK_NULL_HANDLE;
    VkDeviceMemory font_memory_ = VK_NULL_HANDLE;
    VkImageView font_view_ = VK_NULL_HANDLE;
};
