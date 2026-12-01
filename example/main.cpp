// Minimal VulkanSetup example: a spinning triangle you can move with an
// ImGuizmo gizmo, plus an ImGui window.
// Vulkan 1.3, dynamic rendering, synchronization2, vk-bootstrap, VMA, volk.

#include <vksetup/vksetup.hpp>

#include <array>
#include <cstdlib>
#include <fstream>
#include <vector>

namespace {

constexpr uint32_t kFramesInFlight = 2;
constexpr VkFormat kSwapchainFormat = VK_FORMAT_B8G8R8A8_UNORM;

struct Frame {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkSemaphore imageAcquired = VK_NULL_HANDLE;
    VkFence inFlight = VK_NULL_HANDLE;
};

struct App {
    GLFWwindow* window = nullptr;
    vkb::Instance instance;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    vkb::Device device;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;
    VmaAllocator allocator = VK_NULL_HANDLE;

    vkb::Swapchain swapchain;
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainViews;
    std::vector<VkSemaphore> renderFinished; // one per swapchain image
    bool swapchainDirty = false;

    std::array<Frame, kFramesInFlight> frames;
    uint32_t frameIndex = 0;

    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;

    // Camera + object transform, edited with ImGuizmo.
    glm::mat4 view = glm::lookAt(glm::vec3(0.0f, 0.0f, 2.5f), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 proj{1.0f};  // OpenGL-style (what ImGuizmo expects)
    glm::mat4 model{1.0f};
};

std::vector<uint32_t> readSpirv(const char* path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        std::fprintf(stderr, "failed to open %s\n", path);
        std::abort();
    }
    std::vector<uint32_t> code(static_cast<size_t>(file.tellg()) / sizeof(uint32_t));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(code.data()), static_cast<std::streamsize>(code.size() * sizeof(uint32_t)));
    return code;
}

VkShaderModule loadShader(VkDevice device, const char* path)
{
    auto code = readSpirv(path);
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = code.size() * sizeof(uint32_t);
    info.pCode = code.data();
    VkShaderModule module;
    VK_CHECK(vkCreateShaderModule(device, &info, nullptr, &module));
    return module;
}

void destroySwapchainViews(App& app)
{
    for (VkImageView view : app.swapchainViews) vkDestroyImageView(app.device, view, nullptr);
    for (VkSemaphore s : app.renderFinished) vkDestroySemaphore(app.device, s, nullptr);
    app.swapchainViews.clear();
    app.renderFinished.clear();
}

void createSwapchain(App& app)
{
    int width = 0, height = 0;
    glfwGetFramebufferSize(app.window, &width, &height);

    auto result = vkb::SwapchainBuilder{app.device}
        .set_old_swapchain(app.swapchain)
        .set_desired_format({kSwapchainFormat, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR})
        .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .set_desired_extent(static_cast<uint32_t>(width), static_cast<uint32_t>(height))
        .add_image_usage_flags(VK_IMAGE_USAGE_TRANSFER_DST_BIT)
        .build();
    if (!result) {
        std::fprintf(stderr, "swapchain: %s\n", result.error().message().c_str());
        std::abort();
    }

    destroySwapchainViews(app);
    vkb::destroy_swapchain(app.swapchain);

    app.swapchain = result.value();
    app.swapchainImages = app.swapchain.get_images().value();
    app.swapchainViews = app.swapchain.get_image_views().value();

    app.renderFinished.resize(app.swapchainImages.size());
    for (VkSemaphore& s : app.renderFinished) {
        VkSemaphoreCreateInfo info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_CHECK(vkCreateSemaphore(app.device, &info, nullptr, &s));
    }
}

void recreateSwapchain(App& app)
{
    int width = 0, height = 0;
    glfwGetFramebufferSize(app.window, &width, &height);
    while (width == 0 || height == 0) { // minimized
        glfwWaitEvents();
        glfwGetFramebufferSize(app.window, &width, &height);
    }
    vkDeviceWaitIdle(app.device);
    createSwapchain(app);
    app.swapchainDirty = false;
}

void createPipeline(App& app)
{
    VkShaderModule vert = loadShader(app.device, VKSETUP_SHADER_DIR "/triangle.vert.spv");
    VkShaderModule frag = loadShader(app.device, VKSETUP_SHADER_DIR "/triangle.frag.spv");

    VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4)};
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &push;
    VK_CHECK(vkCreatePipelineLayout(app.device, &layoutInfo, nullptr, &app.pipelineLayout));

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vert, "main"};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, frag, "main"};

    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL;
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &blendAttachment;

    VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = dynamicStates;

    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &kSwapchainFormat;

    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.pNext = &rendering;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &vertexInput;
    info.pInputAssemblyState = &inputAssembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &multisample;
    info.pColorBlendState = &blend;
    info.pDynamicState = &dynamic;
    info.layout = app.pipelineLayout;
    VK_CHECK(vkCreateGraphicsPipelines(app.device, VK_NULL_HANDLE, 1, &info, nullptr, &app.pipeline));

    vkDestroyShaderModule(app.device, vert, nullptr);
    vkDestroyShaderModule(app.device, frag, nullptr);
}

void initImGui(App& app)
{
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForVulkan(app.window, true);

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = app.instance;
    info.PhysicalDevice = app.device.physical_device;
    info.Device = app.device;
    info.QueueFamily = app.queueFamily;
    info.Queue = app.queue;
    info.DescriptorPoolSize = 16; // let the backend own its pool
    info.MinImageCount = 2;
    info.ImageCount = static_cast<uint32_t>(app.swapchainImages.size());
    info.UseDynamicRendering = true;
    info.PipelineInfoMain.PipelineRenderingCreateInfo = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    info.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    info.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &kSwapchainFormat;
    info.CheckVkResultFn = [](VkResult r) { VK_CHECK(r); };
    ImGui_ImplVulkan_Init(&info);
}

void transition(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to,
                VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess)
{
    VkImageMemoryBarrier2 barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    barrier.srcStageMask = srcStage;
    barrier.srcAccessMask = srcAccess;
    barrier.dstStageMask = dstStage;
    barrier.dstAccessMask = dstAccess;
    barrier.oldLayout = from;
    barrier.newLayout = to;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dep.imageMemoryBarrierCount = 1;
    dep.pImageMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(cmd, &dep);
}

void drawFrame(App& app, float angle)
{
    Frame& frame = app.frames[app.frameIndex];
    VK_CHECK(vkWaitForFences(app.device, 1, &frame.inFlight, VK_TRUE, UINT64_MAX));

    uint32_t imageIndex = 0;
    VkResult acquire = vkAcquireNextImageKHR(app.device, app.swapchain, UINT64_MAX,
                                             frame.imageAcquired, VK_NULL_HANDLE, &imageIndex);
    if (acquire == VK_ERROR_OUT_OF_DATE_KHR) {
        app.swapchainDirty = true;
        return;
    }
    if (acquire != VK_SUBOPTIMAL_KHR) VK_CHECK(acquire);
    VK_CHECK(vkResetFences(app.device, 1, &frame.inFlight));

    VkImage image = app.swapchainImages[imageIndex];
    VkExtent2D extent = app.swapchain.extent;

    VK_CHECK(vkResetCommandPool(app.device, frame.pool, 0));
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK_CHECK(vkBeginCommandBuffer(frame.cmd, &begin));

    transition(frame.cmd, image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0,
               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

    VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    color.imageView = app.swapchainViews[imageIndex];
    color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.clearValue.color = {{0.08f, 0.08f, 0.10f, 1.0f}};

    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea = {{0, 0}, extent};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &color;
    vkCmdBeginRendering(frame.cmd, &rendering);

    VkViewport viewport{0.0f, 0.0f, float(extent.width), float(extent.height), 0.0f, 1.0f};
    VkRect2D scissor{{0, 0}, extent};
    vkCmdSetViewport(frame.cmd, 0, 1, &viewport);
    vkCmdSetScissor(frame.cmd, 0, 1, &scissor);

    // Vulkan's clip space Y points down; flip it for rendering only.
    glm::mat4 vkProj = app.proj;
    vkProj[1][1] *= -1.0f;
    glm::mat4 transform = vkProj * app.view * app.model *
                          glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 0.0f, 1.0f));
    vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, app.pipeline);
    vkCmdPushConstants(frame.cmd, app.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(transform), &transform);
    vkCmdDraw(frame.cmd, 3, 1, 0, 0);

    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frame.cmd);

    vkCmdEndRendering(frame.cmd);

    transition(frame.cmd, image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
               VK_PIPELINE_STAGE_2_NONE, 0);

    VK_CHECK(vkEndCommandBuffer(frame.cmd));

    VkSemaphore renderFinished = app.renderFinished[imageIndex];
    VkSemaphoreSubmitInfo waitInfo{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    waitInfo.semaphore = frame.imageAcquired;
    waitInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSemaphoreSubmitInfo signalInfo{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    signalInfo.semaphore = renderFinished;
    signalInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;
    VkCommandBufferSubmitInfo cmdInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    cmdInfo.commandBuffer = frame.cmd;

    VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    submit.waitSemaphoreInfoCount = 1;
    submit.pWaitSemaphoreInfos = &waitInfo;
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &cmdInfo;
    submit.signalSemaphoreInfoCount = 1;
    submit.pSignalSemaphoreInfos = &signalInfo;
    VK_CHECK(vkQueueSubmit2(app.queue, 1, &submit, frame.inFlight));

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &renderFinished;
    present.swapchainCount = 1;
    present.pSwapchains = &app.swapchain.swapchain;
    present.pImageIndices = &imageIndex;
    VkResult presentResult = vkQueuePresentKHR(app.queue, &present);
    if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR)
        app.swapchainDirty = true;
    else
        VK_CHECK(presentResult);

    app.frameIndex = (app.frameIndex + 1) % kFramesInFlight;
}

} // namespace

int main()
{
    App app;

    // 1. Loader + window --------------------------------------------------------
    if (!vksetup::initLoader()) return 1;
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    app.window = glfwCreateWindow(1280, 720, "VulkanSetup", nullptr, nullptr);
    glfwSetWindowUserPointer(app.window, &app);
    glfwSetFramebufferSizeCallback(app.window, [](GLFWwindow* w, int, int) {
        static_cast<App*>(glfwGetWindowUserPointer(w))->swapchainDirty = true;
    });

    // 2. Instance -----------------------------------------------------------------
    uint32_t glfwExtCount = 0;
    const char** glfwExts = glfwGetRequiredInstanceExtensions(&glfwExtCount);

    auto instanceResult = vkb::InstanceBuilder{vkGetInstanceProcAddr}
        .set_app_name("VulkanSetup")
        .require_api_version(1, 3, 0)
        .enable_extensions(glfwExtCount, glfwExts)
#ifndef NDEBUG
        .request_validation_layers()
        .use_default_debug_messenger()
#endif
        .build();
    if (!instanceResult) {
        std::fprintf(stderr, "instance: %s\n", instanceResult.error().message().c_str());
        return 1;
    }
    app.instance = instanceResult.value();
    volkLoadInstanceOnly(app.instance);

    VK_CHECK(glfwCreateWindowSurface(app.instance, app.window, nullptr, &app.surface));

    // 3. Physical + logical device -------------------------------------------------
    VkPhysicalDeviceVulkan13Features features13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    features13.dynamicRendering = VK_TRUE;
    features13.synchronization2 = VK_TRUE;

    VkPhysicalDeviceVulkan12Features features12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    features12.bufferDeviceAddress = VK_TRUE;
    features12.descriptorIndexing = VK_TRUE;

    auto physResult = vkb::PhysicalDeviceSelector{app.instance}
        .set_minimum_version(1, 3)
        .set_required_features_13(features13)
        .set_required_features_12(features12)
        .set_surface(app.surface)
        .select();
    if (!physResult) {
        std::fprintf(stderr, "physical device: %s\n", physResult.error().message().c_str());
        return 1;
    }
    std::printf("GPU: %s\n", physResult.value().name.c_str());

    auto deviceResult = vkb::DeviceBuilder{physResult.value()}.build();
    if (!deviceResult) {
        std::fprintf(stderr, "device: %s\n", deviceResult.error().message().c_str());
        return 1;
    }
    app.device = deviceResult.value();
    volkLoadDevice(app.device);

    app.queue = app.device.get_queue(vkb::QueueType::graphics).value();
    app.queueFamily = app.device.get_queue_index(vkb::QueueType::graphics).value();

    // 4. VMA ---------------------------------------------------------------------------
    app.allocator = vksetup::createAllocator(app.instance, app.device,
                                             VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT);

    // 5. Swapchain, per-frame objects, pipeline, ImGui -----------------------------
    createSwapchain(app);

    for (Frame& frame : app.frames) {
        VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        poolInfo.queueFamilyIndex = app.queueFamily;
        VK_CHECK(vkCreateCommandPool(app.device, &poolInfo, nullptr, &frame.pool));

        VkCommandBufferAllocateInfo allocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        allocInfo.commandPool = frame.pool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1;
        VK_CHECK(vkAllocateCommandBuffers(app.device, &allocInfo, &frame.cmd));

        VkSemaphoreCreateInfo semInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VK_CHECK(vkCreateSemaphore(app.device, &semInfo, nullptr, &frame.imageAcquired));

        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VK_CHECK(vkCreateFence(app.device, &fenceInfo, nullptr, &frame.inFlight));
    }

    createPipeline(app);
    initImGui(app);

    // 6. Main loop ---------------------------------------------------------------------
    float speed = 1.0f;
    ImGuizmo::OPERATION gizmoOp = ImGuizmo::TRANSLATE;
    float angle = 0.0f;
    // VKSETUP_AUTOCLOSE=<seconds> closes the window automatically (handy for CI).
    const char* autoCloseEnv = std::getenv("VKSETUP_AUTOCLOSE");
    double autoClose = autoCloseEnv ? std::atof(autoCloseEnv) : 0.0;
    double last = glfwGetTime();
    while (!glfwWindowShouldClose(app.window)) {
        glfwPollEvents();
        if (autoClose > 0.0 && glfwGetTime() > autoClose) glfwSetWindowShouldClose(app.window, GLFW_TRUE);
        if (app.swapchainDirty) recreateSwapchain(app);

        double now = glfwGetTime();
        angle += speed * float(now - last);
        last = now;

        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();

        ImGui::Begin("VulkanSetup");
        ImGui::Text("%.1f FPS", ImGui::GetIO().Framerate);
        ImGui::SliderFloat("Spin speed", &speed, -5.0f, 5.0f);
        ImGui::RadioButton("Translate", reinterpret_cast<int*>(&gizmoOp), ImGuizmo::TRANSLATE); ImGui::SameLine();
        ImGui::RadioButton("Rotate", reinterpret_cast<int*>(&gizmoOp), ImGuizmo::ROTATE); ImGui::SameLine();
        ImGui::RadioButton("Scale", reinterpret_cast<int*>(&gizmoOp), ImGuizmo::SCALE);
        ImGui::End();

        ImGuiIO& io = ImGui::GetIO();
        app.proj = glm::perspective(glm::radians(60.0f), io.DisplaySize.x / io.DisplaySize.y, 0.1f, 100.0f);
        ImGuizmo::SetRect(0.0f, 0.0f, io.DisplaySize.x, io.DisplaySize.y);
        ImGuizmo::Manipulate(glm::value_ptr(app.view), glm::value_ptr(app.proj), gizmoOp, ImGuizmo::WORLD,
                             glm::value_ptr(app.model));

        ImGui::Render();

        drawFrame(app, angle);
    }

    // 7. Cleanup -------------------------------------------------------------------------
    vkDeviceWaitIdle(app.device);

    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    vkDestroyPipeline(app.device, app.pipeline, nullptr);
    vkDestroyPipelineLayout(app.device, app.pipelineLayout, nullptr);
    for (Frame& frame : app.frames) {
        vkDestroyFence(app.device, frame.inFlight, nullptr);
        vkDestroySemaphore(app.device, frame.imageAcquired, nullptr);
        vkDestroyCommandPool(app.device, frame.pool, nullptr);
    }
    destroySwapchainViews(app);
    vkb::destroy_swapchain(app.swapchain);
    vmaDestroyAllocator(app.allocator);
    vkb::destroy_device(app.device);
    vkb::destroy_surface(app.instance, app.surface);
    vkb::destroy_instance(app.instance);
    glfwDestroyWindow(app.window);
    glfwTerminate();
    return 0;
}
