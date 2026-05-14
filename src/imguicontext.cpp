#include "imguicontext.h"

#include <GLFW/glfw3.h>
#include <VkBootstrap.h>
#include <cstring>
#include <fstream>
#include <imgui.h>
#include <stdexcept>
#include <string>

namespace {

struct PlatformRenderWindow {
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    vkb::Swapchain swapchain{};
    std::vector<VkImageView> image_views;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<VkCommandBuffer> command_buffers;
    std::vector<VkSemaphore> image_available;
    std::vector<VkSemaphore> render_finished;
    std::vector<VkFence> in_flight;
    uint32_t image_count = 0;
    uint32_t frame_base = 0;
    size_t frame = 0;
};

ImGuiContextLayer* g_context = nullptr;
uint32_t g_next_frame_base = 64;

std::vector<char> readBinaryFile(const char* path)
{
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file) throw std::runtime_error(std::string("failed to open shader: ") + path);
    const auto size = file.tellg();
    std::vector<char> data(static_cast<size_t>(size));
    file.seekg(0);
    file.read(data.data(), size);
    return data;
}

VkShaderModule createShader(VkDevice device, const char* path)
{
    const auto code = readBinaryFile(path);
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = code.size();
    info.pCode = reinterpret_cast<const uint32_t*>(code.data());
    VkShaderModule shader = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device, &info, nullptr, &shader) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module");
    }
    return shader;
}

void check(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) throw std::runtime_error(message);
}

}

void rendererCreateWindow(ImGuiViewport* viewport)
{
    auto* data = IM_NEW(PlatformRenderWindow)();
    viewport->RendererUserData = data;

    auto* window = static_cast<GLFWwindow*>(viewport->PlatformHandle);
    check(glfwCreateWindowSurface(g_context->vulkan().instance, window, nullptr, &data->surface), "failed to create viewport surface");

    vkb::SwapchainBuilder builder(g_context->vulkan().physical_device, g_context->vulkan().device, data->surface, g_context->vulkan().graphics_queue_family, g_context->vulkan().graphics_queue_family);
    auto result = builder
        .set_desired_extent(static_cast<uint32_t>(viewport->Size.x), static_cast<uint32_t>(viewport->Size.y))
        .set_desired_format({g_context->vulkan().surface_format, g_context->vulkan().color_space})
        .build();
    if (!result) throw std::runtime_error(result.error().message());
    data->swapchain = result.value();
    data->image_views = data->swapchain.get_image_views().value();
    data->image_count = static_cast<uint32_t>(data->image_views.size());
    data->frame_base = g_next_frame_base;
    g_next_frame_base += data->image_count + 4;

    data->framebuffers.resize(data->image_count);
    for (uint32_t i = 0; i < data->image_count; ++i) {
        VkImageView attachment = data->image_views[i];
        VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        info.renderPass = g_context->vulkan().render_pass;
        info.attachmentCount = 1;
        info.pAttachments = &attachment;
        info.width = data->swapchain.extent.width;
        info.height = data->swapchain.extent.height;
        info.layers = 1;
        check(vkCreateFramebuffer(g_context->vulkan().device, &info, nullptr, &data->framebuffers[i]), "failed to create viewport framebuffer");
    }

    data->command_buffers.resize(data->image_count);
    VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    alloc.commandPool = g_context->vulkan().command_pool;
    alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc.commandBufferCount = data->image_count;
    check(vkAllocateCommandBuffers(g_context->vulkan().device, &alloc, data->command_buffers.data()), "failed to allocate viewport command buffers");

    VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    data->image_available.resize(data->image_count);
    data->render_finished.resize(data->image_count);
    data->in_flight.resize(data->image_count);
    for (uint32_t i = 0; i < data->image_count; ++i) {
        check(vkCreateSemaphore(g_context->vulkan().device, &sem, nullptr, &data->image_available[i]), "failed to create viewport semaphore");
        check(vkCreateSemaphore(g_context->vulkan().device, &sem, nullptr, &data->render_finished[i]), "failed to create viewport semaphore");
        check(vkCreateFence(g_context->vulkan().device, &fence, nullptr, &data->in_flight[i]), "failed to create viewport fence");
    }
}

void rendererDestroyWindow(ImGuiViewport* viewport)
{
    auto* data = static_cast<PlatformRenderWindow*>(viewport->RendererUserData);
    if (!data) return;
    vkDeviceWaitIdle(g_context->vulkan().device);
    if (!data->command_buffers.empty()) {
        vkFreeCommandBuffers(g_context->vulkan().device, g_context->vulkan().command_pool, static_cast<uint32_t>(data->command_buffers.size()), data->command_buffers.data());
    }
    for (VkFence fence : data->in_flight) vkDestroyFence(g_context->vulkan().device, fence, nullptr);
    for (VkSemaphore semaphore : data->render_finished) vkDestroySemaphore(g_context->vulkan().device, semaphore, nullptr);
    for (VkSemaphore semaphore : data->image_available) vkDestroySemaphore(g_context->vulkan().device, semaphore, nullptr);
    for (VkFramebuffer framebuffer : data->framebuffers) vkDestroyFramebuffer(g_context->vulkan().device, framebuffer, nullptr);
    data->swapchain.destroy_image_views(data->image_views);
    vkb::destroy_swapchain(data->swapchain);
    if (data->surface) vkDestroySurfaceKHR(g_context->vulkan().instance, data->surface, nullptr);
    IM_DELETE(data);
    viewport->RendererUserData = nullptr;
}

void rendererSetWindowSize(ImGuiViewport* viewport, ImVec2)
{
    rendererDestroyWindow(viewport);
    rendererCreateWindow(viewport);
}

void rendererRenderWindow(ImGuiViewport* viewport, void*)
{
    auto* data = static_cast<PlatformRenderWindow*>(viewport->RendererUserData);
    if (!data || viewport->DrawData == nullptr || data->image_count == 0) return;

    const uint32_t frame = static_cast<uint32_t>(data->frame % data->image_count);
    vkWaitForFences(g_context->vulkan().device, 1, &data->in_flight[frame], VK_TRUE, UINT64_MAX);

    uint32_t image_index = 0;
    VkResult result = vkAcquireNextImageKHR(g_context->vulkan().device, data->swapchain.swapchain, UINT64_MAX, data->image_available[frame], VK_NULL_HANDLE, &image_index);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        rendererSetWindowSize(viewport, viewport->Size);
        return;
    }
    check(result, "failed to acquire viewport image");

    vkResetFences(g_context->vulkan().device, 1, &data->in_flight[frame]);
    VkCommandBuffer command_buffer = data->command_buffers[image_index];
    vkResetCommandBuffer(command_buffer, 0);

    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    check(vkBeginCommandBuffer(command_buffer, &begin), "failed to begin viewport command buffer");
    VkClearValue clear{};
    clear.color = {{0.08f, 0.09f, 0.10f, 1.0f}};
    VkRenderPassBeginInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    pass.renderPass = g_context->vulkan().render_pass;
    pass.framebuffer = data->framebuffers[image_index];
    pass.renderArea.extent = data->swapchain.extent;
    pass.clearValueCount = 1;
    pass.pClearValues = &clear;
    vkCmdBeginRenderPass(command_buffer, &pass, VK_SUBPASS_CONTENTS_INLINE);
    g_context->render(command_buffer, viewport->DrawData, data->frame_base + image_index);
    vkCmdEndRenderPass(command_buffer);
    check(vkEndCommandBuffer(command_buffer), "failed to end viewport command buffer");

    VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = &data->image_available[frame];
    submit.pWaitDstStageMask = &wait_stage;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command_buffer;
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = &data->render_finished[frame];
    check(vkQueueSubmit(g_context->vulkan().graphics_queue, 1, &submit, data->in_flight[frame]), "failed to submit viewport");

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &data->render_finished[frame];
    present.swapchainCount = 1;
    present.pSwapchains = &data->swapchain.swapchain;
    present.pImageIndices = &image_index;
    result = vkQueuePresentKHR(g_context->vulkan().present_queue, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        rendererSetWindowSize(viewport, viewport->Size);
    } else {
        check(result, "failed to present viewport");
    }
    data->frame++;
}

void ImGuiContextLayer::init(const ImGuiVulkanConfig& config)
{
    config_ = config;
    g_context = this;
    frames_.resize(config_.frame_count);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
    io.BackendRendererName = "vkimgui_custom_vulkan";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasViewports;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 0.0f;

    VkDescriptorPoolSize pool_size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
    VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pool_info.maxSets = 1;
    pool_info.poolSizeCount = 1;
    pool_info.pPoolSizes = &pool_size;
    check(vkCreateDescriptorPool(config_.device, &pool_info, nullptr, &descriptor_pool_), "failed to create imgui descriptor pool");

    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 0;
    binding.descriptorCount = 1;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layout_info.bindingCount = 1;
    layout_info.pBindings = &binding;
    check(vkCreateDescriptorSetLayout(config_.device, &layout_info, nullptr, &descriptor_set_layout_), "failed to create imgui descriptor set layout");

    uploadFonts();
    createPipeline();

    ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
    platform_io.Renderer_CreateWindow = rendererCreateWindow;
    platform_io.Renderer_DestroyWindow = rendererDestroyWindow;
    platform_io.Renderer_SetWindowSize = rendererSetWindowSize;
    platform_io.Renderer_RenderWindow = rendererRenderWindow;
}

void ImGuiContextLayer::shutdown()
{
    if (config_.device == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(config_.device);
    destroyFrameBuffers();
    if (pipeline_) vkDestroyPipeline(config_.device, pipeline_, nullptr);
    if (pipeline_layout_) vkDestroyPipelineLayout(config_.device, pipeline_layout_, nullptr);
    if (font_view_) vkDestroyImageView(config_.device, font_view_, nullptr);
    if (font_image_) vkDestroyImage(config_.device, font_image_, nullptr);
    if (font_memory_) vkFreeMemory(config_.device, font_memory_, nullptr);
    if (font_sampler_) vkDestroySampler(config_.device, font_sampler_, nullptr);
    if (descriptor_set_layout_) vkDestroyDescriptorSetLayout(config_.device, descriptor_set_layout_, nullptr);
    if (descriptor_pool_) vkDestroyDescriptorPool(config_.device, descriptor_pool_, nullptr);
    ImGui::DestroyContext();
    config_ = {};
    g_context = nullptr;
}

void ImGuiContextLayer::newFrame()
{
    ImGui::NewFrame();
}

void ImGuiContextLayer::renderPlatformWindows()
{
    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
    }
}

uint32_t ImGuiContextLayer::findMemoryType(uint32_t type_filter, VkMemoryPropertyFlags properties) const
{
    VkPhysicalDeviceMemoryProperties memory_properties{};
    vkGetPhysicalDeviceMemoryProperties(config_.physical_device, &memory_properties);
    for (uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
        if ((type_filter & (1u << i)) && ((memory_properties.memoryTypes[i].propertyFlags & properties) == properties)) {
            return i;
        }
    }
    throw std::runtime_error("failed to find suitable memory type");
}

void ImGuiContextLayer::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& memory) const
{
    VkBufferCreateInfo buffer_info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    buffer_info.size = size;
    buffer_info.usage = usage;
    buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    check(vkCreateBuffer(config_.device, &buffer_info, nullptr, &buffer), "failed to create imgui buffer");

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(config_.device, buffer, &requirements);

    VkMemoryAllocateInfo allocate_info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocate_info.allocationSize = requirements.size;
    allocate_info.memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, properties);
    check(vkAllocateMemory(config_.device, &allocate_info, nullptr, &memory), "failed to allocate imgui buffer memory");
    check(vkBindBufferMemory(config_.device, buffer, memory, 0), "failed to bind imgui buffer memory");
}

void ImGuiContextLayer::uploadFonts()
{
    ImGuiIO& io = ImGui::GetIO();
    unsigned char* pixels = nullptr;
    int width = 0;
    int height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
    const VkDeviceSize upload_size = static_cast<VkDeviceSize>(width) * static_cast<VkDeviceSize>(height) * 4;

    VkBuffer staging_buffer = VK_NULL_HANDLE;
    VkDeviceMemory staging_memory = VK_NULL_HANDLE;
    createBuffer(upload_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, staging_buffer, staging_memory);
    void* mapped = nullptr;
    vkMapMemory(config_.device, staging_memory, 0, upload_size, 0, &mapped);
    std::memcpy(mapped, pixels, static_cast<size_t>(upload_size));
    vkUnmapMemory(config_.device, staging_memory);

    VkImageCreateInfo image_info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    image_info.imageType = VK_IMAGE_TYPE_2D;
    image_info.format = VK_FORMAT_R8G8B8A8_UNORM;
    image_info.extent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1};
    image_info.mipLevels = 1;
    image_info.arrayLayers = 1;
    image_info.samples = VK_SAMPLE_COUNT_1_BIT;
    image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
    image_info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    check(vkCreateImage(config_.device, &image_info, nullptr, &font_image_), "failed to create font image");

    VkMemoryRequirements image_requirements{};
    vkGetImageMemoryRequirements(config_.device, font_image_, &image_requirements);
    VkMemoryAllocateInfo image_allocate{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    image_allocate.allocationSize = image_requirements.size;
    image_allocate.memoryTypeIndex = findMemoryType(image_requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    check(vkAllocateMemory(config_.device, &image_allocate, nullptr, &font_memory_), "failed to allocate font image memory");
    check(vkBindImageMemory(config_.device, font_image_, font_memory_, 0), "failed to bind font image memory");

    VkCommandBufferAllocateInfo cmd_alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cmd_alloc.commandPool = config_.command_pool;
    cmd_alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cmd_alloc.commandBufferCount = 1;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    check(vkAllocateCommandBuffers(config_.device, &cmd_alloc, &cmd), "failed to allocate font upload command buffer");

    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(cmd, &begin), "failed to begin font upload command buffer");

    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = font_image_;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    VkBufferImageCopy region{};
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1;
    region.imageExtent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1};
    vkCmdCopyBufferToImage(cmd, staging_buffer, font_image_, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    check(vkEndCommandBuffer(cmd), "failed to end font upload command buffer");

    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cmd;
    check(vkQueueSubmit(config_.graphics_queue, 1, &submit, VK_NULL_HANDLE), "failed to submit font upload");
    vkQueueWaitIdle(config_.graphics_queue);
    vkFreeCommandBuffers(config_.device, config_.command_pool, 1, &cmd);
    vkDestroyBuffer(config_.device, staging_buffer, nullptr);
    vkFreeMemory(config_.device, staging_memory, nullptr);

    VkImageViewCreateInfo view_info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view_info.image = font_image_;
    view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view_info.format = VK_FORMAT_R8G8B8A8_UNORM;
    view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    view_info.subresourceRange.levelCount = 1;
    view_info.subresourceRange.layerCount = 1;
    check(vkCreateImageView(config_.device, &view_info, nullptr, &font_view_), "failed to create font image view");

    VkSamplerCreateInfo sampler_info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sampler_info.magFilter = VK_FILTER_LINEAR;
    sampler_info.minFilter = VK_FILTER_LINEAR;
    sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler_info.maxLod = 1.0f;
    check(vkCreateSampler(config_.device, &sampler_info, nullptr, &font_sampler_), "failed to create font sampler");

    VkDescriptorSetAllocateInfo set_alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    set_alloc.descriptorPool = descriptor_pool_;
    set_alloc.descriptorSetCount = 1;
    set_alloc.pSetLayouts = &descriptor_set_layout_;
    check(vkAllocateDescriptorSets(config_.device, &set_alloc, &descriptor_set_), "failed to allocate imgui descriptor set");

    VkDescriptorImageInfo descriptor_image{};
    descriptor_image.sampler = font_sampler_;
    descriptor_image.imageView = font_view_;
    descriptor_image.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = descriptor_set_;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &descriptor_image;
    vkUpdateDescriptorSets(config_.device, 1, &write, 0, nullptr);
    io.Fonts->SetTexID(reinterpret_cast<ImTextureID>(descriptor_set_));
}

void ImGuiContextLayer::createPipeline()
{
    const std::string shader_dir = VKIMGUI_SHADER_DIR;
    VkShaderModule vert = createShader(config_.device, (shader_dir + "/imgui.vert.spv").c_str());
    VkShaderModule frag = createShader(config_.device, (shader_dir + "/imgui.frag.spv").c_str());

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag;
    stages[1].pName = "main";

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(ImDrawVert);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attributes[3]{};
    attributes[0] = {0, 0, VK_FORMAT_R32G32_SFLOAT, IM_OFFSETOF(ImDrawVert, pos)};
    attributes[1] = {1, 0, VK_FORMAT_R32G32_SFLOAT, IM_OFFSETOF(ImDrawVert, uv)};
    attributes[2] = {2, 0, VK_FORMAT_R8G8B8A8_UNORM, IM_OFFSETOF(ImDrawVert, col)};

    VkPipelineVertexInputStateCreateInfo vertex_input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertex_input.vertexBindingDescriptionCount = 1;
    vertex_input.pVertexBindingDescriptions = &binding;
    vertex_input.vertexAttributeDescriptionCount = 3;
    vertex_input.pVertexAttributeDescriptions = attributes;

    VkPipelineInputAssemblyStateCreateInfo input_assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo viewport_state{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport_state.viewportCount = 1;
    viewport_state.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = config_.samples;

    VkPipelineColorBlendAttachmentState blend_attachment{};
    blend_attachment.blendEnable = VK_TRUE;
    blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend_attachment.colorBlendOp = VK_BLEND_OP_ADD;
    blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend_attachment.alphaBlendOp = VK_BLEND_OP_ADD;
    blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &blend_attachment;

    VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamic_states;

    VkPushConstantRange push_constant{};
    push_constant.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    push_constant.size = sizeof(float) * 4;

    VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout_info.setLayoutCount = 1;
    layout_info.pSetLayouts = &descriptor_set_layout_;
    layout_info.pushConstantRangeCount = 1;
    layout_info.pPushConstantRanges = &push_constant;
    check(vkCreatePipelineLayout(config_.device, &layout_info, nullptr, &pipeline_layout_), "failed to create imgui pipeline layout");

    VkGraphicsPipelineCreateInfo pipeline_info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipeline_info.stageCount = 2;
    pipeline_info.pStages = stages;
    pipeline_info.pVertexInputState = &vertex_input;
    pipeline_info.pInputAssemblyState = &input_assembly;
    pipeline_info.pViewportState = &viewport_state;
    pipeline_info.pRasterizationState = &raster;
    pipeline_info.pMultisampleState = &multisample;
    pipeline_info.pColorBlendState = &blend;
    pipeline_info.pDynamicState = &dynamic;
    pipeline_info.layout = pipeline_layout_;
    pipeline_info.renderPass = config_.render_pass;
    check(vkCreateGraphicsPipelines(config_.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline_), "failed to create imgui pipeline");

    vkDestroyShaderModule(config_.device, frag, nullptr);
    vkDestroyShaderModule(config_.device, vert, nullptr);
}

void ImGuiContextLayer::render(VkCommandBuffer command_buffer, ImDrawData* draw_data, uint32_t frame_index)
{
    if (!draw_data || draw_data->TotalVtxCount == 0) return;
    if (frame_index >= frames_.size()) frames_.resize(frame_index + 1);
    FrameBuffers& frame = frames_[frame_index];

    const VkDeviceSize vertex_size = static_cast<VkDeviceSize>(draw_data->TotalVtxCount) * sizeof(ImDrawVert);
    const VkDeviceSize index_size = static_cast<VkDeviceSize>(draw_data->TotalIdxCount) * sizeof(ImDrawIdx);
    if (frame.vertex_size < vertex_size) {
        if (frame.vertex_buffer) vkDestroyBuffer(config_.device, frame.vertex_buffer, nullptr);
        if (frame.vertex_memory) vkFreeMemory(config_.device, frame.vertex_memory, nullptr);
        frame.vertex_size = vertex_size + 5000 * sizeof(ImDrawVert);
        createBuffer(frame.vertex_size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, frame.vertex_buffer, frame.vertex_memory);
    }
    if (frame.index_size < index_size) {
        if (frame.index_buffer) vkDestroyBuffer(config_.device, frame.index_buffer, nullptr);
        if (frame.index_memory) vkFreeMemory(config_.device, frame.index_memory, nullptr);
        frame.index_size = index_size + 10000 * sizeof(ImDrawIdx);
        createBuffer(frame.index_size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, frame.index_buffer, frame.index_memory);
    }

    ImDrawVert* vtx_dst = nullptr;
    ImDrawIdx* idx_dst = nullptr;
    vkMapMemory(config_.device, frame.vertex_memory, 0, vertex_size, 0, reinterpret_cast<void**>(&vtx_dst));
    vkMapMemory(config_.device, frame.index_memory, 0, index_size, 0, reinterpret_cast<void**>(&idx_dst));
    for (int n = 0; n < draw_data->CmdListsCount; ++n) {
        const ImDrawList* cmd_list = draw_data->CmdLists[n];
        std::memcpy(vtx_dst, cmd_list->VtxBuffer.Data, static_cast<size_t>(cmd_list->VtxBuffer.Size) * sizeof(ImDrawVert));
        std::memcpy(idx_dst, cmd_list->IdxBuffer.Data, static_cast<size_t>(cmd_list->IdxBuffer.Size) * sizeof(ImDrawIdx));
        vtx_dst += cmd_list->VtxBuffer.Size;
        idx_dst += cmd_list->IdxBuffer.Size;
    }
    vkUnmapMemory(config_.device, frame.vertex_memory);
    vkUnmapMemory(config_.device, frame.index_memory);

    VkViewport viewport{};
    viewport.width = draw_data->DisplaySize.x * draw_data->FramebufferScale.x;
    viewport.height = draw_data->DisplaySize.y * draw_data->FramebufferScale.y;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);

    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(command_buffer, 0, 1, &frame.vertex_buffer, &offset);
    vkCmdBindIndexBuffer(command_buffer, frame.index_buffer, 0, sizeof(ImDrawIdx) == 2 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
    vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout_, 0, 1, &descriptor_set_, 0, nullptr);

    const float scale_translate[4] = {
        2.0f / draw_data->DisplaySize.x,
        2.0f / draw_data->DisplaySize.y,
        -1.0f - draw_data->DisplayPos.x * (2.0f / draw_data->DisplaySize.x),
        -1.0f - draw_data->DisplayPos.y * (2.0f / draw_data->DisplaySize.y),
    };
    vkCmdPushConstants(command_buffer, pipeline_layout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(scale_translate), scale_translate);

    int vertex_offset = 0;
    uint32_t index_offset = 0;
    const ImVec2 clip_offset = draw_data->DisplayPos;
    const ImVec2 clip_scale = draw_data->FramebufferScale;
    for (int n = 0; n < draw_data->CmdListsCount; ++n) {
        const ImDrawList* cmd_list = draw_data->CmdLists[n];
        for (int cmd_i = 0; cmd_i < cmd_list->CmdBuffer.Size; ++cmd_i) {
            const ImDrawCmd* pcmd = &cmd_list->CmdBuffer[cmd_i];
            if (pcmd->UserCallback) {
                pcmd->UserCallback(cmd_list, pcmd);
                continue;
            }
            ImVec2 clip_min((pcmd->ClipRect.x - clip_offset.x) * clip_scale.x, (pcmd->ClipRect.y - clip_offset.y) * clip_scale.y);
            ImVec2 clip_max((pcmd->ClipRect.z - clip_offset.x) * clip_scale.x, (pcmd->ClipRect.w - clip_offset.y) * clip_scale.y);
            if (clip_max.x <= clip_min.x || clip_max.y <= clip_min.y) continue;
            VkRect2D scissor{};
            scissor.offset.x = static_cast<int32_t>(clip_min.x > 0.0f ? clip_min.x : 0.0f);
            scissor.offset.y = static_cast<int32_t>(clip_min.y > 0.0f ? clip_min.y : 0.0f);
            scissor.extent.width = static_cast<uint32_t>(clip_max.x - clip_min.x);
            scissor.extent.height = static_cast<uint32_t>(clip_max.y - clip_min.y);
            vkCmdSetScissor(command_buffer, 0, 1, &scissor);
            vkCmdDrawIndexed(command_buffer, pcmd->ElemCount, 1, pcmd->IdxOffset + index_offset, static_cast<int32_t>(pcmd->VtxOffset + vertex_offset), 0);
        }
        index_offset += static_cast<uint32_t>(cmd_list->IdxBuffer.Size);
        vertex_offset += cmd_list->VtxBuffer.Size;
    }
}

void ImGuiContextLayer::destroyFrameBuffers()
{
    for (FrameBuffers& frame : frames_) {
        if (frame.vertex_buffer) vkDestroyBuffer(config_.device, frame.vertex_buffer, nullptr);
        if (frame.vertex_memory) vkFreeMemory(config_.device, frame.vertex_memory, nullptr);
        if (frame.index_buffer) vkDestroyBuffer(config_.device, frame.index_buffer, nullptr);
        if (frame.index_memory) vkFreeMemory(config_.device, frame.index_memory, nullptr);
    }
    frames_.clear();
}
