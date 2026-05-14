#include "renderwindow.h"

#include <GLFW/glfw3.h>
#include <fstream>
#include <imgui.h>
#include <stdexcept>

namespace {

void check(VkResult result, const char* message)
{
    if (result != VK_SUCCESS) throw std::runtime_error(message);
}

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

void framebufferResizeCallback(GLFWwindow* window, int, int)
{
    auto* resized = static_cast<bool*>(glfwGetWindowUserPointer(window));
    if (resized) *resized = true;
}

}

void RenderWindow::init()
{
    createWindow();
    createInstance();
    createDevice();
    createSwapchain();
    createRenderPass();
    createTrianglePipeline();
    createFramebuffers();
    createCommandPool();
    createCommandBuffers();
    createSyncObjects();
}

void RenderWindow::createWindow()
{
#if defined(__linux__) && defined(GLFW_PLATFORM_X11)
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
    if (!glfwInit()) throw std::runtime_error("failed to initialize GLFW");
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
    window_ = glfwCreateWindow(1280, 720, "Vulkan ImGui Triangle", nullptr, nullptr);
    if (!window_) throw std::runtime_error("failed to create GLFW window");
    glfwSetWindowUserPointer(window_, &framebuffer_resized_);
    glfwSetFramebufferSizeCallback(window_, framebufferResizeCallback);
}

void RenderWindow::createInstance()
{
    uint32_t extension_count = 0;
    const char** extensions = glfwGetRequiredInstanceExtensions(&extension_count);

    vkb::InstanceBuilder builder;
    auto result = builder
        .set_app_name("Vulkan ImGui Triangle")
        .require_api_version(1, 0, 0)
        .enable_extensions(extension_count, extensions)
        .build();
    if (!result) throw std::runtime_error(result.error().message());
    instance_ = result.value();

    check(glfwCreateWindowSurface(instance_.instance, window_, nullptr, &surface_), "failed to create window surface");
}

void RenderWindow::createDevice()
{
    vkb::PhysicalDeviceSelector selector(instance_);
    auto physical_result = selector.set_surface(surface_).select();
    if (!physical_result) throw std::runtime_error(physical_result.error().message());
    physical_device_ = physical_result.value();

    vkb::DeviceBuilder builder(physical_device_);
    auto device_result = builder.build();
    if (!device_result) throw std::runtime_error(device_result.error().message());
    device_ = device_result.value();

    auto graphics = device_.get_queue(vkb::QueueType::graphics);
    auto present = device_.get_queue(vkb::QueueType::present);
    auto graphics_family = device_.get_queue_index(vkb::QueueType::graphics);
    if (!graphics || !present || !graphics_family) throw std::runtime_error("failed to get Vulkan queues");
    graphics_queue_ = graphics.value();
    present_queue_ = present.value();
    graphics_queue_family_ = graphics_family.value();
}

void RenderWindow::createSwapchain()
{
    vkb::SwapchainBuilder builder(device_);
    auto result = builder
        .set_old_swapchain(swapchain_)
        .set_desired_format({VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR})
        .add_fallback_format({VK_FORMAT_R8G8B8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR})
        .build();
    if (!result) throw std::runtime_error(result.error().message());
    vkb::destroy_swapchain(swapchain_);
    swapchain_ = result.value();
    swapchain_format_ = swapchain_.image_format;
    swapchain_extent_ = swapchain_.extent;
    swapchain_images_ = swapchain_.get_images().value();
    swapchain_image_views_ = swapchain_.get_image_views().value();
}

void RenderWindow::createRenderPass()
{
    VkAttachmentDescription color{};
    color.format = swapchain_format_;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference color_ref{};
    color_ref.attachment = 0;
    color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &color_ref;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo info{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    info.attachmentCount = 1;
    info.pAttachments = &color;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 1;
    info.pDependencies = &dependency;
    check(vkCreateRenderPass(device_.device, &info, nullptr, &render_pass_), "failed to create render pass");
}

VkShaderModule RenderWindow::createShaderModule(const char* path) const
{
    const auto code = readBinaryFile(path);
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = code.size();
    info.pCode = reinterpret_cast<const uint32_t*>(code.data());
    VkShaderModule shader = VK_NULL_HANDLE;
    check(vkCreateShaderModule(device_.device, &info, nullptr, &shader), "failed to create shader module");
    return shader;
}

void RenderWindow::createTrianglePipeline()
{
    const std::string shader_dir = VKIMGUI_SHADER_DIR;
    VkShaderModule vert = createShaderModule((shader_dir + "/triangle.vert.spv").c_str());
    VkShaderModule frag = createShaderModule((shader_dir + "/triangle.frag.spv").c_str());

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertex_input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo input_assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport_state{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport_state.viewportCount = 1;
    viewport_state.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_BACK_BIT;
    raster.frontFace = VK_FRONT_FACE_CLOCKWISE;
    raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState blend_attachment{};
    blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &blend_attachment;
    VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamic_states;
    VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    check(vkCreatePipelineLayout(device_.device, &layout_info, nullptr, &triangle_pipeline_layout_), "failed to create triangle pipeline layout");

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
    pipeline_info.layout = triangle_pipeline_layout_;
    pipeline_info.renderPass = render_pass_;
    check(vkCreateGraphicsPipelines(device_.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &triangle_pipeline_), "failed to create triangle pipeline");
    vkDestroyShaderModule(device_.device, frag, nullptr);
    vkDestroyShaderModule(device_.device, vert, nullptr);
}

void RenderWindow::createFramebuffers()
{
    framebuffers_.resize(swapchain_image_views_.size());
    for (size_t i = 0; i < swapchain_image_views_.size(); ++i) {
        VkImageView attachments[] = {swapchain_image_views_[i]};
        VkFramebufferCreateInfo info{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        info.renderPass = render_pass_;
        info.attachmentCount = 1;
        info.pAttachments = attachments;
        info.width = swapchain_extent_.width;
        info.height = swapchain_extent_.height;
        info.layers = 1;
        check(vkCreateFramebuffer(device_.device, &info, nullptr, &framebuffers_[i]), "failed to create framebuffer");
    }
}

void RenderWindow::createCommandPool()
{
    VkCommandPoolCreateInfo info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    info.queueFamilyIndex = graphics_queue_family_;
    check(vkCreateCommandPool(device_.device, &info, nullptr, &command_pool_), "failed to create command pool");
}

void RenderWindow::createCommandBuffers()
{
    command_buffers_.resize(swapchain_images_.size());
    VkCommandBufferAllocateInfo info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    info.commandPool = command_pool_;
    info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    info.commandBufferCount = static_cast<uint32_t>(command_buffers_.size());
    check(vkAllocateCommandBuffers(device_.device, &info, command_buffers_.data()), "failed to allocate command buffers");
}

void RenderWindow::createSyncObjects()
{
    image_available_.resize(kMaxFramesInFlight);
    render_finished_.resize(swapchain_images_.size());
    in_flight_.resize(kMaxFramesInFlight);
    image_in_flight_.resize(swapchain_images_.size(), VK_NULL_HANDLE);
    VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fence_info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    for (size_t i = 0; i < swapchain_images_.size(); ++i) check(vkCreateSemaphore(device_.device, &semaphore_info, nullptr, &render_finished_[i]), "failed to create render-finished semaphore");
    for (int i = 0; i < kMaxFramesInFlight; ++i) {
        check(vkCreateSemaphore(device_.device, &semaphore_info, nullptr, &image_available_[i]), "failed to create image-available semaphore");
        check(vkCreateFence(device_.device, &fence_info, nullptr, &in_flight_[i]), "failed to create in-flight fence");
    }
}

void RenderWindow::recordCommandBuffer(VkCommandBuffer command_buffer, uint32_t image_index, ImGuiContextLayer& imgui)
{
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    check(vkBeginCommandBuffer(command_buffer, &begin), "failed to begin command buffer");

    VkClearValue clear{};
    clear.color = {{0.08f, 0.09f, 0.10f, 1.0f}};
    VkRenderPassBeginInfo render_pass{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    render_pass.renderPass = render_pass_;
    render_pass.framebuffer = framebuffers_[image_index];
    render_pass.renderArea.extent = swapchain_extent_;
    render_pass.clearValueCount = 1;
    render_pass.pClearValues = &clear;
    vkCmdBeginRenderPass(command_buffer, &render_pass, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{};
    viewport.width = static_cast<float>(swapchain_extent_.width);
    viewport.height = static_cast<float>(swapchain_extent_.height);
    viewport.maxDepth = 1.0f;
    VkRect2D scissor{{0, 0}, swapchain_extent_};
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, triangle_pipeline_);
    vkCmdDraw(command_buffer, 3, 1, 0, 0);

    imgui.render(command_buffer, ImGui::GetDrawData(), image_index);

    vkCmdEndRenderPass(command_buffer);
    check(vkEndCommandBuffer(command_buffer), "failed to end command buffer");
}

void RenderWindow::draw(ImGuiContextLayer& imgui)
{
    check(vkWaitForFences(device_.device, 1, &in_flight_[current_frame_], VK_TRUE, UINT64_MAX), "failed waiting for frame fence");
    uint32_t image_index = 0;
    VkResult result = vkAcquireNextImageKHR(device_.device, swapchain_.swapchain, UINT64_MAX, image_available_[current_frame_], VK_NULL_HANDLE, &image_index);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreateSwapchain();
        return;
    }
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) throw std::runtime_error("failed to acquire swapchain image");

    if (image_in_flight_[image_index] != VK_NULL_HANDLE) check(vkWaitForFences(device_.device, 1, &image_in_flight_[image_index], VK_TRUE, UINT64_MAX), "failed waiting for image fence");
    image_in_flight_[image_index] = in_flight_[current_frame_];

    check(vkResetFences(device_.device, 1, &in_flight_[current_frame_]), "failed to reset frame fence");
    check(vkResetCommandBuffer(command_buffers_[image_index], 0), "failed to reset command buffer");
    recordCommandBuffer(command_buffers_[image_index], image_index, imgui);

    VkSemaphore wait_semaphores[] = {image_available_[current_frame_]};
    VkPipelineStageFlags wait_stages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    VkSemaphore signal_semaphores[] = {render_finished_[image_index]};
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = 1;
    submit.pWaitSemaphores = wait_semaphores;
    submit.pWaitDstStageMask = wait_stages;
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &command_buffers_[image_index];
    submit.signalSemaphoreCount = 1;
    submit.pSignalSemaphores = signal_semaphores;
    check(vkQueueSubmit(graphics_queue_, 1, &submit, in_flight_[current_frame_]), "failed to submit frame");

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = signal_semaphores;
    present.swapchainCount = 1;
    present.pSwapchains = &swapchain_.swapchain;
    present.pImageIndices = &image_index;
    result = vkQueuePresentKHR(present_queue_, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebuffer_resized_) {
        framebuffer_resized_ = false;
        recreateSwapchain();
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("failed to present swapchain image");
    }
    current_frame_ = (current_frame_ + 1) % kMaxFramesInFlight;
}

void RenderWindow::recreateSwapchain()
{
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window_, &width, &height);
    while (width == 0 || height == 0) {
        glfwWaitEvents();
        glfwGetFramebufferSize(window_, &width, &height);
    }
    vkDeviceWaitIdle(device_.device);
    cleanupSwapchain();
    createSwapchain();
    createFramebuffers();
    createCommandBuffers();
    image_in_flight_.assign(swapchain_images_.size(), VK_NULL_HANDLE);
    for (VkSemaphore semaphore : render_finished_) vkDestroySemaphore(device_.device, semaphore, nullptr);
    render_finished_.resize(swapchain_images_.size());
    VkSemaphoreCreateInfo semaphore_info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (VkSemaphore& semaphore : render_finished_) check(vkCreateSemaphore(device_.device, &semaphore_info, nullptr, &semaphore), "failed to recreate render-finished semaphore");
}

void RenderWindow::cleanupSwapchain()
{
    if (!command_buffers_.empty()) {
        vkFreeCommandBuffers(device_.device, command_pool_, static_cast<uint32_t>(command_buffers_.size()), command_buffers_.data());
        command_buffers_.clear();
    }
    for (VkFramebuffer framebuffer : framebuffers_) vkDestroyFramebuffer(device_.device, framebuffer, nullptr);
    framebuffers_.clear();
    swapchain_.destroy_image_views(swapchain_image_views_);
    swapchain_image_views_.clear();
    swapchain_images_.clear();
}

void RenderWindow::shutdown()
{
    if (device_.device) vkDeviceWaitIdle(device_.device);
    cleanupSwapchain();
    for (VkSemaphore semaphore : render_finished_) vkDestroySemaphore(device_.device, semaphore, nullptr);
    for (VkSemaphore semaphore : image_available_) vkDestroySemaphore(device_.device, semaphore, nullptr);
    for (VkFence fence : in_flight_) vkDestroyFence(device_.device, fence, nullptr);
    if (command_pool_) vkDestroyCommandPool(device_.device, command_pool_, nullptr);
    if (triangle_pipeline_) vkDestroyPipeline(device_.device, triangle_pipeline_, nullptr);
    if (triangle_pipeline_layout_) vkDestroyPipelineLayout(device_.device, triangle_pipeline_layout_, nullptr);
    if (render_pass_) vkDestroyRenderPass(device_.device, render_pass_, nullptr);
    vkb::destroy_swapchain(swapchain_);
    vkb::destroy_device(device_);
    if (surface_) vkb::destroy_surface(instance_, surface_);
    vkb::destroy_instance(instance_);
    if (window_) glfwDestroyWindow(window_);
    glfwTerminate();
}

bool RenderWindow::shouldClose() const
{
    return glfwWindowShouldClose(window_);
}

void RenderWindow::waitIdle() const
{
    vkDeviceWaitIdle(device_.device);
}

ImGuiVulkanConfig RenderWindow::imguiConfig() const
{
    ImGuiVulkanConfig config{};
    config.instance = instance_.instance;
    config.physical_device = physical_device_.physical_device;
    config.device = device_.device;
    config.graphics_queue = graphics_queue_;
    config.present_queue = present_queue_;
    config.graphics_queue_family = graphics_queue_family_;
    config.command_pool = command_pool_;
    config.render_pass = render_pass_;
    config.surface_format = swapchain_format_;
    config.samples = VK_SAMPLE_COUNT_1_BIT;
    config.frame_count = static_cast<uint32_t>(swapchain_images_.size());
    return config;
}
