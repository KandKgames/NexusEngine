#include "renderer/Device.hpp"
#include <volk.h>
#include <GLFW/glfw3.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <cstring>
namespace nx {
namespace {
void check(VkResult r) {
    if (r < 0)
        throw std::runtime_error("Vulkan error " + std::to_string(r));
}
struct VK final : Device {
    VkInstance instance{};
    VkPhysicalDevice gpu{};
    VkDevice dev{};
    VkQueue queue{};
    uint32_t family{};
    ImGui_ImplVulkanH_Window wd;
    bool ui{}, resize{};
    VkDescriptorSetLayout layout{};
    VkPipelineLayout pipelineLayout{};
    VkDescriptorPool pool{};
    VkDescriptorSet set{}, texture{};
    VkPipeline pipe[4]{};
    VkBuffer buffers[2]{};
    VkDeviceMemory memory[3]{};
    void* mapped{};
    VkImage image{};
    VkImageView view{};
    VkSampler sampler{};
    uint32_t width{}, height{};
    bool cascades{};
    const char* name() const override { return "Vulkan"; }
    void allocate(int i, VkMemoryRequirements req, VkMemoryPropertyFlags flags) {
        VkPhysicalDeviceMemoryProperties props;
        vkGetPhysicalDeviceMemoryProperties(gpu, &props);
        for (uint32_t n = 0; n < props.memoryTypeCount; ++n)
            if ((req.memoryTypeBits & (1u << n)) &&
                (props.memoryTypes[n].propertyFlags & flags) == flags) {
                VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                a.allocationSize = req.size;
                a.memoryTypeIndex = n;
                check(vkAllocateMemory(dev, &a, nullptr, &memory[i]));
                return;
            }
        throw std::runtime_error("GPU memory type unavailable");
    }
    void resources() {
        VkDescriptorSetLayoutBinding bindings[3]{};
        VkDescriptorBufferInfo info[2]{};
        VkWriteDescriptorSet writes[3]{};
        for (uint32_t i = 0; i < 3; i++) {
            auto type =
                i == 2 ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            bindings[i] = {i, type, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
            writes[i] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            writes[i].dstBinding = i;
            writes[i].descriptorCount = 1;
            writes[i].descriptorType = type;
            if (i == 2)
                break;
            VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
            b.size = i ? frameBytes : capacity;
            b.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
            check(vkCreateBuffer(dev, &b, nullptr, &buffers[i]));
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(dev, buffers[i], &req);
            allocate(i, req,
                     i ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
                       : VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                             VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            check(vkBindBufferMemory(dev, buffers[i], memory[i], 0));
            info[i] = {buffers[i], 0, b.size};
            writes[i].pBufferInfo = &info[i];
        }
        check(vkMapMemory(dev, memory[0], 0, capacity, 0, &mapped));
        VkImageCreateInfo im{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        im.imageType = VK_IMAGE_TYPE_2D;
        im.format = VK_FORMAT_R8G8B8A8_UNORM;
        im.extent = {maxWidth, maxHeight, 1};
        im.mipLevels = im.arrayLayers = 1;
        im.samples = VK_SAMPLE_COUNT_1_BIT;
        im.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        check(vkCreateImage(dev, &im, nullptr, &image));
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(dev, image, &req);
        allocate(2, req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkBindImageMemory(dev, image, memory[2], 0));
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        v.image = image;
        v.format = im.format;
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(dev, &v, nullptr, &view));
        VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        s.magFilter = s.minFilter = VK_FILTER_LINEAR;
        s.addressModeU = s.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(dev, &s, nullptr, &sampler));
        texture = ImGui_ImplVulkan_AddTexture(sampler, view, VK_IMAGE_LAYOUT_GENERAL);
        VkDescriptorSetLayoutCreateInfo l{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        l.bindingCount = 3;
        l.pBindings = bindings;
        check(vkCreateDescriptorSetLayout(dev, &l, nullptr, &layout));
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pl.setLayoutCount = 1;
        pl.pSetLayouts = &layout;
        check(vkCreatePipelineLayout(dev, &pl, nullptr, &pipelineLayout));
        VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                                        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1}};
        VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        dp.maxSets = 1;
        dp.poolSizeCount = 2;
        dp.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(dev, &dp, nullptr, &pool));
        VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        alloc.descriptorPool = pool;
        alloc.descriptorSetCount = 1;
        alloc.pSetLayouts = &layout;
        check(vkAllocateDescriptorSets(dev, &alloc, &set));
        VkDescriptorImageInfo ii{VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_GENERAL};
        writes[2].pImageInfo = &ii;
        for (auto& w : writes)
            w.dstSet = set;
        vkUpdateDescriptorSets(dev, 3, writes, 0, nullptr);
    }
    bool reload() override {
        VkPipeline next[4]{};
        for (int i = 0; i < 4; i++) {
            const char* shaders[] = {"assets/shadow.spv", "assets/geometry.spv",
                                     "assets/lighting.spv", "assets/post.spv"};
            auto bytes = read(shaders[i]);
            VkShaderModuleCreateInfo mod{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
            mod.codeSize = bytes.size();
            mod.pCode = reinterpret_cast<const uint32_t*>(bytes.data());
            VkShaderModule shader{};
            VkResult result = VK_ERROR_INITIALIZATION_FAILED;
            if (bytes.size() >= 20 && bytes.size() % 4 == 0 &&
                vkCreateShaderModule(dev, &mod, nullptr, &shader) == VK_SUCCESS) {
                VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
                ci.layout = pipelineLayout;
                ci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
                ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
                ci.stage.module = shader;
                ci.stage.pName = "main";
                result = vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &ci, nullptr, &next[i]);
                vkDestroyShaderModule(dev, shader, nullptr);
            }
            if (result != VK_SUCCESS) {
                for (auto p : next)
                    vkDestroyPipeline(dev, p, nullptr);
                error = "Cannot load SPIR-V";
                return false;
            }
        }
        vkDeviceWaitIdle(dev);
        for (int i = 0; i < 4; i++) {
            vkDestroyPipeline(dev, pipe[i], nullptr);
            pipe[i] = next[i];
        }
        error.clear();
        return true;
    }
    bool init(bool hidden) {
        if (volkInitialize() != VK_SUCCESS || !glfwVulkanSupported())
            return false;
        window = makeWindow(false, hidden);
        if (!window)
            return false;
        VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ci.ppEnabledExtensionNames = glfwGetRequiredInstanceExtensions(&ci.enabledExtensionCount);
        if (!ci.ppEnabledExtensionNames)
            return false;
        check(vkCreateInstance(&ci, nullptr, &instance));
        volkLoadInstance(instance);
        check(glfwCreateWindowSurface(instance, window, nullptr, &wd.Surface));
        gpu = ImGui_ImplVulkanH_SelectPhysicalDevice(instance);
        if (!gpu)
            return false;
        uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, nullptr);
        std::vector<VkQueueFamilyProperties> props(count);
        vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, props.data());
        for (family = 0; family < count; family++) {
            VkBool32 supported{};
            vkGetPhysicalDeviceSurfaceSupportKHR(gpu, family, wd.Surface, &supported);
            if (supported && (props[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
                (props[family].queueFlags & VK_QUEUE_COMPUTE_BIT))
                break;
        }
        if (family == count)
            return false;
        float priority = 1;
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q.queueFamilyIndex = family;
        q.queueCount = 1;
        q.pQueuePriorities = &priority;
        const char* ext = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        dc.queueCreateInfoCount = 1;
        dc.pQueueCreateInfos = &q;
        dc.enabledExtensionCount = 1;
        dc.ppEnabledExtensionNames = &ext;
        check(vkCreateDevice(gpu, &dc, nullptr, &dev));
        volkLoadDevice(dev);
        vkGetDeviceQueue(dev, family, 0, &queue);
        VkFormat formats[] = {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM};
        wd.SurfaceFormat = ImGui_ImplVulkanH_SelectSurfaceFormat(gpu, wd.Surface, formats, 2,
                                                                 VK_COLORSPACE_SRGB_NONLINEAR_KHR);
        wd.PresentMode = VK_PRESENT_MODE_FIFO_KHR;
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        rebuild(w, h);
        ImGui_ImplGlfw_InitForVulkan(window, true);
        ImGui_ImplVulkan_InitInfo cfg{};
        cfg.Instance = instance;
        cfg.PhysicalDevice = gpu;
        cfg.Device = dev;
        cfg.QueueFamily = family;
        cfg.Queue = queue;
        cfg.DescriptorPoolSize = 32;
        cfg.RenderPass = wd.RenderPass;
        cfg.MinImageCount = 2;
        cfg.ImageCount = wd.ImageCount;
        cfg.CheckVkResultFn = check;
        cfg.ApiVersion = VK_API_VERSION_1_0;
        ImGui_ImplVulkan_Init(&cfg);
        ui = true;
        resources();
        return reload();
    }
    void rebuild(int w, int h) {
        vkDeviceWaitIdle(dev);
        ImGui_ImplVulkanH_CreateOrResizeWindow(instance, gpu, dev, &wd, family, nullptr, w, h, 2);
        wd.FrameIndex = wd.SemaphoreIndex = 0;
        resize = false;
    }
    void begin() override {
        vkQueueWaitIdle(queue);
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        width = 0;
    }
    ImTextureID draw(const Packet& data, int w, int h) override {
        std::memcpy(mapped, data.data(), data.size() * sizeof(vec4));
        width = w;
        height = h;
        cascades = data[4].w > 1.5f;
        return (ImTextureID)texture;
    }
    void present() override {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (!w || !h)
            return;
        if (resize || wd.Width != w || wd.Height != h)
            rebuild(w, h);
        auto& sem = wd.FrameSemaphores[wd.SemaphoreIndex];
        auto result =
            vkAcquireNextImageKHR(dev, wd.Swapchain, UINT64_MAX, sem.ImageAcquiredSemaphore,
                                  VK_NULL_HANDLE, &wd.FrameIndex);
        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            resize = true;
            return;
        }
        check(result);
        auto& frame = wd.Frames[wd.FrameIndex];
        auto cmd = frame.CommandBuffer;
        check(vkResetCommandPool(dev, frame.CommandPool, 0));
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(cmd, &begin));
        if (width) {
            VkImageMemoryBarrier transition{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            transition.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
            transition.newLayout = VK_IMAGE_LAYOUT_GENERAL;
            transition.srcQueueFamilyIndex = transition.dstQueueFamilyIndex =
                VK_QUEUE_FAMILY_IGNORED;
            transition.image = image;
            transition.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                 VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                                 &transition);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1, &set,
                                    0, nullptr);
            for (int i = 0; i < 4; i++) {
                if (!i && !cascades)
                    continue;
                vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipe[i]);
                vkCmdDispatch(cmd, i ? (width + 7) / 8 : 96, i ? (height + 7) / 8 : 32, 1);
                VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
                b.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
                b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
                vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                     i == 3 ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
                                            : VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                     0, 1, &b, 0, nullptr, 0, nullptr);
            }
        }
        VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
        rp.renderPass = wd.RenderPass;
        rp.framebuffer = frame.Framebuffer;
        rp.renderArea.extent = {uint32_t(wd.Width), uint32_t(wd.Height)};
        rp.clearValueCount = 1;
        rp.pClearValues = &wd.ClearValue;
        vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
        vkCmdEndRenderPass(cmd);
        check(vkEndCommandBuffer(cmd));
        VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &sem.ImageAcquiredSemaphore;
        submit.pWaitDstStageMask = &stage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &cmd;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &sem.RenderCompleteSemaphore;
        check(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
        VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        p.waitSemaphoreCount = 1;
        p.pWaitSemaphores = &sem.RenderCompleteSemaphore;
        p.swapchainCount = 1;
        p.pSwapchains = &wd.Swapchain;
        p.pImageIndices = &wd.FrameIndex;
        result = vkQueuePresentKHR(queue, &p);
        if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
            resize = true;
        else
            check(result);
        wd.SemaphoreIndex = (wd.SemaphoreIndex + 1) % wd.SemaphoreCount;
    }
    ~VK() {
        if (dev) {
            vkDeviceWaitIdle(dev);
            if (texture)
                ImGui_ImplVulkan_RemoveTexture(texture);
            if (ui) {
                ImGui_ImplVulkan_Shutdown();
                ImGui_ImplGlfw_Shutdown();
            }
            if (mapped)
                vkUnmapMemory(dev, memory[0]);
            for (auto p : pipe)
                vkDestroyPipeline(dev, p, nullptr);
            vkDestroyPipelineLayout(dev, pipelineLayout, nullptr);
            vkDestroyDescriptorPool(dev, pool, nullptr);
            vkDestroyDescriptorSetLayout(dev, layout, nullptr);
            vkDestroySampler(dev, sampler, nullptr);
            vkDestroyImageView(dev, view, nullptr);
            vkDestroyImage(dev, image, nullptr);
            for (auto b : buffers)
                vkDestroyBuffer(dev, b, nullptr);
            for (auto m : memory)
                vkFreeMemory(dev, m, nullptr);
            ImGui_ImplVulkanH_DestroyWindow(instance, dev, &wd, nullptr);
            vkDestroyDevice(dev, nullptr);
        } else if (wd.Surface)
            vkDestroySurfaceKHR(instance, wd.Surface, nullptr);
        if (instance)
            vkDestroyInstance(instance, nullptr);
        if (window)
            glfwDestroyWindow(window);
    }
};
} // namespace
std::unique_ptr<Device> vulkan(bool hidden) {
    try {
        auto d = std::make_unique<VK>();
        if (d->init(hidden))
            return d;
        std::cerr << d->error;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
    }
    return {};
}
} // namespace nx
