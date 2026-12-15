// STARFALL Vulkan backend. One reusable host stream and command buffer.
// Present semaphores belong to swapchain images, not submission fences.
#include "star.h"
#include <SDL_vulkan.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vulkan/vulkan.h>

#define VK_OK(expr)                                                                                          \
    do {                                                                                                     \
        VkResult res_ = (expr);                                                                              \
        if (res_ != VK_SUCCESS) {                                                                            \
            SDL_Log("Vulkan %s failed (%d), line %d", #expr, (int)res_, __LINE__);                           \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)
#define INFO(t) .sType = VK_STRUCTURE_TYPE_##t
typedef struct {
    VkBuffer buf;
    VkDeviceMemory mem;
    void *ptr;
} Stream;
typedef struct {
    VkImage image;
    VkImageView view;
    VkFramebuffer fb;
    VkSemaphore ready;
} Target;
static struct {
    SDL_Window *window;
    VkInstance instance;
    VkSurfaceKHR surface;
    VkPhysicalDevice gpu;
    VkDevice dev;
    uint32_t family;
    VkQueue queue;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkSemaphore acquired;
    VkFence done;
    Stream vertices, capture;
    VkImage atlas;
    VkImageView font;
    VkDeviceMemory storage;
    VkSampler sampler;
    VkDescriptorPool descriptors;
    VkDescriptorSetLayout bindings;
    VkDescriptorSet set;
    VkPipelineLayout layout;
    VkRenderPass pass;
    VkSampleCountFlagBits samples, requested;
    VkImage msaa;
    VkImageView msaa_view;
    VkDeviceMemory msaa_mem;
    VkImage depth;
    VkImageView depth_view;
    VkDeviceMemory depth_mem;
    VkFormat depth_format;
    VkPipeline sky, ui, mesh, monitor;
    VkSwapchainKHR swap;
    VkSurfaceFormatKHR format;
    VkExtent2D size;
    int dw, dh;
    bool dirty, can_read, vsync, force_single;
    Target *targets;
    uint32_t n;
} r;

// Compare requests, not realized sample counts. Unsupported modes may
// fall back at resize without repeatedly invalidating the swapchain.
void gpu_settings(int vsync, int aa) {
    VkSampleCountFlagBits requested = aa >= 2   ? VK_SAMPLE_COUNT_4_BIT
                                      : aa == 1 ? VK_SAMPLE_COUNT_2_BIT
                                                : VK_SAMPLE_COUNT_1_BIT;
    bool sync = vsync != 0;
    if (r.vsync != sync || (!r.force_single && r.requested != requested))
        r.dirty = true;
    r.requested = requested;
    r.vsync = sync;
}

static bool context(void) {
    unsigned n = 0;
    if (!SDL_Vulkan_GetInstanceExtensions(r.window, &n, NULL))
        return false;
    const char **ext = calloc(n, sizeof(*ext));
    if (!ext)
        return false;
    if (!SDL_Vulkan_GetInstanceExtensions(r.window, &n, ext)) {
        free(ext);
        return false;
    }
    VkApplicationInfo app = {INFO(APPLICATION_INFO), .pApplicationName = "STARFALL",
                             .apiVersion = VK_API_VERSION_1_0};
    VkInstanceCreateInfo ci = {INFO(INSTANCE_CREATE_INFO), .pApplicationInfo = &app,
                               .enabledExtensionCount = n, .ppEnabledExtensionNames = ext};
    VkResult result = vkCreateInstance(&ci, NULL, &r.instance);
    free(ext);
    VK_OK(result);
    if (!SDL_Vulkan_CreateSurface(r.window, r.instance, &r.surface))
        return false;
    VkPhysicalDevice candidates[32];
    uint32_t count = 32;
    VK_OK(vkEnumeratePhysicalDevices(r.instance, &count, candidates));
    int best = -1;
    for (uint32_t i = 0; i < count; i++) {
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(candidates[i], &props);
        int score = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU     ? 3
                    : props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2
                                                                                 : 1;
        VkQueueFamilyProperties families[64];
        uint32_t nf = 64;
        vkGetPhysicalDeviceQueueFamilyProperties(candidates[i], &nf, families);
        for (uint32_t j = 0; j < nf && score > best; j++) {
            VkBool32 present = 0;
            if (vkGetPhysicalDeviceSurfaceSupportKHR(candidates[i], j, r.surface, &present) != VK_SUCCESS)
                continue;
            if (present && (families[j].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
                r.gpu = candidates[i];
                r.family = j;
                best = score;
            }
        }
    }
    if (!r.gpu)
        return false;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(r.gpu, &props);
    SDL_Log("Vulkan GPU: %s", props.deviceName);
    const float priority = 1;
    const char *swap = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceQueueCreateInfo q = {INFO(DEVICE_QUEUE_CREATE_INFO), .queueFamilyIndex = r.family,
                                 .queueCount = 1, .pQueuePriorities = &priority};
    VkDeviceCreateInfo di = {INFO(DEVICE_CREATE_INFO), .queueCreateInfoCount = 1, .pQueueCreateInfos = &q,
                             .enabledExtensionCount = 1, .ppEnabledExtensionNames = &swap};
    VK_OK(vkCreateDevice(r.gpu, &di, NULL, &r.dev));
    vkGetDeviceQueue(r.dev, r.family, 0, &r.queue);
    VkCommandPoolCreateInfo pool = {INFO(COMMAND_POOL_CREATE_INFO), .queueFamilyIndex = r.family,
                                    .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT};
    VK_OK(vkCreateCommandPool(r.dev, &pool, NULL, &r.pool));
    VkCommandBufferAllocateInfo alloc = {INFO(COMMAND_BUFFER_ALLOCATE_INFO), .commandPool = r.pool,
                                         .commandBufferCount = 1, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY};
    VK_OK(vkAllocateCommandBuffers(r.dev, &alloc, &r.cmd));
    VkFenceCreateInfo fence = {INFO(FENCE_CREATE_INFO), .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    VK_OK(vkCreateFence(r.dev, &fence, NULL, &r.done));
    VkSemaphoreCreateInfo sem = {INFO(SEMAPHORE_CREATE_INFO)};
    VK_OK(vkCreateSemaphore(r.dev, &sem, NULL, &r.acquired));
    return true;
}

static bool memory(VkMemoryRequirements req, VkMemoryPropertyFlags flags, VkDeviceMemory *out) {
    VkPhysicalDeviceMemoryProperties p;
    vkGetPhysicalDeviceMemoryProperties(r.gpu, &p);
    for (uint32_t i = 0; i < p.memoryTypeCount; i++) {
        if (!(req.memoryTypeBits & (1u << i)) || (p.memoryTypes[i].propertyFlags & flags) != flags)
            continue;
        VkMemoryAllocateInfo info = {INFO(MEMORY_ALLOCATE_INFO), .allocationSize = req.size,
                                     .memoryTypeIndex = i};
        VK_OK(vkAllocateMemory(r.dev, &info, NULL, out));
        return true;
    }
    return false;
}
static bool stream(Stream *s, VkDeviceSize size, VkBufferUsageFlags usage) {
    VkBufferCreateInfo b = {INFO(BUFFER_CREATE_INFO), .size = size, .usage = usage};
    VK_OK(vkCreateBuffer(r.dev, &b, NULL, &s->buf));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(r.dev, s->buf, &req);
    if (!memory(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &s->mem))
        return false;
    VK_OK(vkBindBufferMemory(r.dev, s->buf, s->mem, 0));
    VK_OK(vkMapMemory(r.dev, s->mem, 0, size, 0, &s->ptr));
    return true;
}
static void drop_stream(Stream *s) {
    if (s->ptr)
        vkUnmapMemory(r.dev, s->mem);
    vkDestroyBuffer(r.dev, s->buf, NULL);
    vkFreeMemory(r.dev, s->mem, NULL);
    *s = (Stream){0};
}
static bool view(VkImage img, VkFormat fmt, VkImageView *out) {
    VkImageViewCreateInfo v = {INFO(IMAGE_VIEW_CREATE_INFO), .image = img, .viewType = VK_IMAGE_VIEW_TYPE_2D,
                               .format = fmt, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VK_OK(vkCreateImageView(r.dev, &v, NULL, out));
    return true;
}
static void transition(VkImage img, VkImageLayout old, VkImageLayout next, VkPipelineStageFlags src,
                       VkPipelineStageFlags dst, VkAccessFlags before, VkAccessFlags after) {
    VkImageMemoryBarrier barrier = {INFO(IMAGE_MEMORY_BARRIER),
                                    .oldLayout = old,
                                    .newLayout = next,
                                    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                    .srcAccessMask = before,
                                    .dstAccessMask = after,
                                    .image = img,
                                    .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(r.cmd, src, dst, 0, 0, NULL, 0, NULL, 1, &barrier);
}

static bool upload(const uint8_t *atlas) {
    _Static_assert(MAX_VERTS * sizeof(Vertex) >= ATLAS * ATLAS, "atlas staging space");
    if (!stream(&r.vertices, sizeof(Vertex) * MAX_VERTS,
                VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
        return false;
    memcpy(r.vertices.ptr, atlas, ATLAS * ATLAS);
    VkImageCreateInfo im = {INFO(IMAGE_CREATE_INFO),
                            .imageType = VK_IMAGE_TYPE_2D,
                            .format = VK_FORMAT_R8_UNORM,
                            .extent = {ATLAS, ATLAS, 1},
                            .mipLevels = 1,
                            .arrayLayers = 1,
                            .samples = VK_SAMPLE_COUNT_1_BIT,
                            .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT};
    VK_OK(vkCreateImage(r.dev, &im, NULL, &r.atlas));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(r.dev, r.atlas, &req);
    if (!memory(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &r.storage))
        return false;
    VK_OK(vkBindImageMemory(r.dev, r.atlas, r.storage, 0));
    if (!view(r.atlas, im.format, &r.font))
        return false;
    VkCommandBufferBeginInfo begin = {INFO(COMMAND_BUFFER_BEGIN_INFO),
                                      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_OK(vkBeginCommandBuffer(r.cmd, &begin));
    transition(r.atlas, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
               VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
               VK_ACCESS_TRANSFER_WRITE_BIT);
    VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                              .imageExtent = {ATLAS, ATLAS, 1}};
    vkCmdCopyBufferToImage(r.cmd, r.vertices.buf, r.atlas, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
    transition(r.atlas, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
               VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
               VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT);
    VK_OK(vkEndCommandBuffer(r.cmd));
    VkSubmitInfo submit = {INFO(SUBMIT_INFO), .commandBufferCount = 1, .pCommandBuffers = &r.cmd};
    VK_OK(vkQueueSubmit(r.queue, 1, &submit, VK_NULL_HANDLE));
    VK_OK(vkQueueWaitIdle(r.queue));

    VkSamplerCreateInfo sc = {INFO(SAMPLER_CREATE_INFO),
                              .magFilter = VK_FILTER_LINEAR,
                              .minFilter = VK_FILTER_LINEAR,
                              .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                              .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                              .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    VK_OK(vkCreateSampler(r.dev, &sc, NULL, &r.sampler));
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                                            VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo layout = {INFO(DESCRIPTOR_SET_LAYOUT_CREATE_INFO), .bindingCount = 1,
                                              .pBindings = &binding};
    VK_OK(vkCreateDescriptorSetLayout(r.dev, &layout, NULL, &r.bindings));
    VkDescriptorPoolSize poolSize = {binding.descriptorType, 1};
    VkDescriptorPoolCreateInfo pool = {INFO(DESCRIPTOR_POOL_CREATE_INFO), .maxSets = 1, .poolSizeCount = 1,
                                       .pPoolSizes = &poolSize};
    VK_OK(vkCreateDescriptorPool(r.dev, &pool, NULL, &r.descriptors));
    VkDescriptorSetAllocateInfo da = {INFO(DESCRIPTOR_SET_ALLOCATE_INFO), .descriptorPool = r.descriptors,
                                      .descriptorSetCount = 1, .pSetLayouts = &r.bindings};
    VK_OK(vkAllocateDescriptorSets(r.dev, &da, &r.set));
    VkDescriptorImageInfo image = {r.sampler, r.font, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write = {INFO(WRITE_DESCRIPTOR_SET), .dstSet = r.set, .descriptorCount = 1,
                                  .descriptorType = binding.descriptorType, .pImageInfo = &image};
    vkUpdateDescriptorSets(r.dev, 1, &write, 0, NULL);
    VkPushConstantRange range = {VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Sky)};
    VkPipelineLayoutCreateInfo pl = {INFO(PIPELINE_LAYOUT_CREATE_INFO), .setLayoutCount = 1,
                                     .pSetLayouts = &r.bindings, .pushConstantRangeCount = 1,
                                     .pPushConstantRanges = &range};
    VK_OK(vkCreatePipelineLayout(r.dev, &pl, NULL, &r.layout));
    return true;
}

static VkShaderModule shader(const char *path) {
    size_t bytes = 0;
    uint32_t *src = SDL_LoadFile(path, &bytes);
    if (!src || !bytes || bytes % 4) {
        SDL_Log("Cannot read %s", path);
        SDL_free(src);
        return VK_NULL_HANDLE;
    }
    VkShaderModuleCreateInfo ci = {INFO(SHADER_MODULE_CREATE_INFO), .codeSize = bytes, .pCode = src};
    VkShaderModule m = VK_NULL_HANDLE;
    VkResult result = vkCreateShaderModule(r.dev, &ci, NULL, &m);
    SDL_free(src);
    return result == VK_SUCCESS ? m : VK_NULL_HANDLE;
}
static bool pipeline(bool ui, bool depth, bool write, VkPipeline *out) {
    VkShaderModule vert = shader(ui ? "ui.vert.spv" : "sky.vert.spv");
    if (!vert)
        return false;
    VkShaderModule frag = shader(ui ? "ui.frag.spv" : "sky.frag.spv");
    if (!frag) {
        vkDestroyShaderModule(r.dev, vert, NULL);
        return false;
    }
    VkPipelineShaderStageCreateInfo stages[] = {
        {INFO(PIPELINE_SHADER_STAGE_CREATE_INFO), .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vert,
         .pName = "main"},
        {INFO(PIPELINE_SHADER_STAGE_CREATE_INFO), .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = frag,
         .pName = "main"}};
    VkVertexInputBindingDescription binding = {0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, x)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, u)},
        {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Vertex, rgba)}};
    VkPipelineVertexInputStateCreateInfo in = {
        INFO(PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO), .vertexBindingDescriptionCount = ui ? 1 : 0,
        .pVertexBindingDescriptions = &binding, .vertexAttributeDescriptionCount = ui ? 3 : 0,
        .pVertexAttributeDescriptions = attributes};
    VkPipelineInputAssemblyStateCreateInfo ia = {INFO(PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO),
                                                 .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    VkPipelineViewportStateCreateInfo vp = {INFO(PIPELINE_VIEWPORT_STATE_CREATE_INFO), .viewportCount = 1,
                                            .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo rs = {INFO(PIPELINE_RASTERIZATION_STATE_CREATE_INFO),
                                                 .lineWidth = 1.f};
    VkPipelineMultisampleStateCreateInfo ms = {INFO(PIPELINE_MULTISAMPLE_STATE_CREATE_INFO),
                                               .rasterizationSamples = r.samples};
    VkPipelineDepthStencilStateCreateInfo ds = {INFO(PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO),
                                                .depthTestEnable = depth, .depthWriteEnable = write,
                                                .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL};
    VkPipelineColorBlendAttachmentState att = {.blendEnable = ui,
                                               .colorWriteMask = 15,
                                               .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
                                               .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
                                               .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
                                               .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA};
    VkPipelineColorBlendStateCreateInfo cb = {INFO(PIPELINE_COLOR_BLEND_STATE_CREATE_INFO),
                                              .attachmentCount = 1, .pAttachments = &att};
    VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic = {INFO(PIPELINE_DYNAMIC_STATE_CREATE_INFO),
                                                .dynamicStateCount = 2, .pDynamicStates = states};
    VkGraphicsPipelineCreateInfo pipe = {INFO(GRAPHICS_PIPELINE_CREATE_INFO),
                                         .stageCount = 2,
                                         .pStages = stages,
                                         .pVertexInputState = &in,
                                         .pInputAssemblyState = &ia,
                                         .pViewportState = &vp,
                                         .pRasterizationState = &rs,
                                         .pMultisampleState = &ms,
                                         .pDepthStencilState = &ds,
                                         .pColorBlendState = &cb,
                                         .pDynamicState = &dynamic,
                                         .layout = r.layout,
                                         .renderPass = r.pass};
    VkResult result = vkCreateGraphicsPipelines(r.dev, VK_NULL_HANDLE, 1, &pipe, NULL, out);
    vkDestroyShaderModule(r.dev, frag, NULL);
    vkDestroyShaderModule(r.dev, vert, NULL);
    VK_OK(result);
    return true;
}
static void drop_attachments(void) {
    vkDestroyImageView(r.dev, r.depth_view, NULL);
    vkDestroyImage(r.dev, r.depth, NULL);
    vkFreeMemory(r.dev, r.depth_mem, NULL);
    r.depth_view = VK_NULL_HANDLE;
    r.depth = VK_NULL_HANDLE;
    r.depth_mem = VK_NULL_HANDLE;
    vkDestroyImageView(r.dev, r.msaa_view, NULL);
    vkDestroyImage(r.dev, r.msaa, NULL);
    vkFreeMemory(r.dev, r.msaa_mem, NULL);
    r.msaa_view = VK_NULL_HANDLE;
    r.msaa = VK_NULL_HANDLE;
    r.msaa_mem = VK_NULL_HANDLE;
}

// The queue fence ensures only one frame ever uses the shared sample buffer.
// Check the actual presentation format, not just the GPU's global sample limit.
static bool make_msaa(VkSampleCountFlagBits samples) {
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    VkImageFormatProperties support;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(r.gpu, &props);
    if (!(props.limits.framebufferColorSampleCounts & samples) ||
        vkGetPhysicalDeviceImageFormatProperties(r.gpu, r.format.format, VK_IMAGE_TYPE_2D,
                                                 VK_IMAGE_TILING_OPTIMAL, usage, 0, &support) != VK_SUCCESS ||
        !(support.sampleCounts & samples) || r.size.width > support.maxExtent.width ||
        r.size.height > support.maxExtent.height)
        return false;
    VkImageCreateInfo im = {INFO(IMAGE_CREATE_INFO),
                            .imageType = VK_IMAGE_TYPE_2D,
                            .format = r.format.format,
                            .extent = {r.size.width, r.size.height, 1},
                            .mipLevels = 1,
                            .arrayLayers = 1,
                            .samples = samples,
                            .usage = usage};
    VK_OK(vkCreateImage(r.dev, &im, NULL, &r.msaa));
    VkMemoryRequirements req;
    vkGetImageMemoryRequirements(r.dev, r.msaa, &req);
    if (!memory(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &r.msaa_mem))
        return false;
    VK_OK(vkBindImageMemory(r.dev, r.msaa, r.msaa_mem, 0));
    return view(r.msaa, r.format.format, &r.msaa_view);
}
// Depth and color must agree on their sample count. Prefer float depth,
// falling back to the widely supported 16-bit format before reducing AA.
static bool make_depth(VkSampleCountFlagBits samples) {
    const VkFormat formats[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM};
    VkImageUsageFlags usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(r.gpu, &props);
    if (!(props.limits.framebufferDepthSampleCounts & samples))
        return false;
    for (size_t i = 0; i < SDL_arraysize(formats); i++) {
        VkImageFormatProperties cap;
        if (vkGetPhysicalDeviceImageFormatProperties(r.gpu, formats[i], VK_IMAGE_TYPE_2D,
                                                     VK_IMAGE_TILING_OPTIMAL, usage, 0, &cap) != VK_SUCCESS ||
            !(cap.sampleCounts & samples) || r.size.width > cap.maxExtent.width ||
            r.size.height > cap.maxExtent.height)
            continue;
        VkImageCreateInfo im = {INFO(IMAGE_CREATE_INFO), .imageType = VK_IMAGE_TYPE_2D,
                                .format = formats[i],    .extent = {r.size.width, r.size.height, 1},
                                .mipLevels = 1,          .arrayLayers = 1,
                                .samples = samples,      .usage = usage};
        VK_OK(vkCreateImage(r.dev, &im, NULL, &r.depth));
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(r.dev, r.depth, &req);
        if (!memory(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &r.depth_mem))
            return false;
        VK_OK(vkBindImageMemory(r.dev, r.depth, r.depth_mem, 0));
        VkImageViewCreateInfo v = {INFO(IMAGE_VIEW_CREATE_INFO), .image = r.depth,
                                   .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = formats[i],
                                   .subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1}};
        VK_OK(vkCreateImageView(r.dev, &v, NULL, &r.depth_view));
        r.depth_format = formats[i];
        return true;
    }
    return false;
}
static void drop_pass(void) {
    vkDestroyPipeline(r.dev, r.monitor, NULL);
    r.monitor = VK_NULL_HANDLE;
    vkDestroyPipeline(r.dev, r.mesh, NULL);
    r.mesh = VK_NULL_HANDLE;
    vkDestroyPipeline(r.dev, r.ui, NULL);
    vkDestroyPipeline(r.dev, r.sky, NULL);
    vkDestroyRenderPass(r.dev, r.pass, NULL);
    r.ui = VK_NULL_HANDLE;
    r.sky = VK_NULL_HANDLE;
    r.pass = VK_NULL_HANDLE;
}
static bool make_pass(void) {
    bool resolve = r.samples != VK_SAMPLE_COUNT_1_BIT;
    VkAttachmentDescription att = {.format = r.format.format,
                                   .samples = VK_SAMPLE_COUNT_1_BIT,
                                   .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                                   .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                                   .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                   .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                   .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                                   .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentDescription attachments[] = {att, att, att};
    attachments[1].format = r.depth_format;
    attachments[1].samples = r.samples;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    if (resolve) {
        attachments[0].samples = r.samples;
        attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachments[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    }
    VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference dst = {2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depth = {1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                                .colorAttachmentCount = 1,
                                .pColorAttachments = &ref,
                                .pDepthStencilAttachment = &depth,
                                .pResolveAttachments = resolve ? &dst : NULL};
    VkPipelineStageFlags stages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                  VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                  VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    VkSubpassDependency dep = {.srcSubpass = VK_SUBPASS_EXTERNAL,
                               .dstSubpass = 0,
                               .srcStageMask = stages,
                               .dstStageMask = stages,
                               .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT};
    VkRenderPassCreateInfo ci = {INFO(RENDER_PASS_CREATE_INFO),
                                 .attachmentCount = resolve ? 3 : 2,
                                 .pAttachments = attachments,
                                 .subpassCount = 1,
                                 .pSubpasses = &sub,
                                 .dependencyCount = 1,
                                 .pDependencies = &dep};
    VK_OK(vkCreateRenderPass(r.dev, &ci, NULL, &r.pass));
    // Test screens against the room, but never let their coplanar background
    // triangles mask the next layer of glyphs at oblique viewing angles.
    return pipeline(false, false, false, &r.sky) && pipeline(true, false, false, &r.ui) &&
           pipeline(true, true, true, &r.mesh) && pipeline(true, true, false, &r.monitor);
}
static void drop_targets(void) {
    for (uint32_t i = 0; i < r.n; i++) {
        vkDestroyFramebuffer(r.dev, r.targets[i].fb, NULL);
        vkDestroyImageView(r.dev, r.targets[i].view, NULL);
        vkDestroySemaphore(r.dev, r.targets[i].ready, NULL);
    }
    free(r.targets);
    r.targets = NULL;
    r.n = 0;
    vkDestroySwapchainKHR(r.dev, r.swap, NULL);
    r.swap = VK_NULL_HANDLE;
    drop_attachments();
    drop_stream(&r.capture);
}
static bool resize(int w, int h) {
    VkSurfaceCapabilitiesKHR cap;
    VK_OK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(r.gpu, r.surface, &cap));
    VkExtent2D size = cap.currentExtent;
    if (size.width == UINT32_MAX) {
        size.width = SDL_clamp((uint32_t)w, cap.minImageExtent.width, cap.maxImageExtent.width);
        size.height = SDL_clamp((uint32_t)h, cap.minImageExtent.height, cap.maxImageExtent.height);
    }
    if (!size.width || !size.height) {
        r.dirty = true;
        return true;
    }
    VK_OK(vkDeviceWaitIdle(r.dev));
    drop_targets();
    r.size = size;
    r.dw = w;
    r.dh = h;
    r.dirty = false;
    if (!r.pass) {
        VkSurfaceFormatKHR formats[128];
        uint32_t n = 128;
        VK_OK(vkGetPhysicalDeviceSurfaceFormatsKHR(r.gpu, r.surface, &n, formats));
        for (uint32_t i = 0; i < n; i++) {
            if (formats[i].format == VK_FORMAT_UNDEFINED)
                formats[i].format = VK_FORMAT_B8G8R8A8_UNORM;
            if (formats[i].format == VK_FORMAT_B8G8R8A8_UNORM ||
                formats[i].format == VK_FORMAT_R8G8B8A8_UNORM) {
                r.format = formats[i];
                if (r.format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
                    break;
            }
        }
        if (!r.format.format)
            return false;
    }
    VkSampleCountFlagBits samples = r.force_single ? VK_SAMPLE_COUNT_1_BIT : r.requested;
    VkFormat previous_depth = r.depth_format;
    while ((samples != VK_SAMPLE_COUNT_1_BIT && !make_msaa(samples)) || !make_depth(samples)) {
        drop_attachments();
        if (samples == VK_SAMPLE_COUNT_1_BIT)
            return false;
        samples = samples == VK_SAMPLE_COUNT_4_BIT ? VK_SAMPLE_COUNT_2_BIT : VK_SAMPLE_COUNT_1_BIT;
    }
    bool resolve = samples != VK_SAMPLE_COUNT_1_BIT;
    if (samples != r.samples || r.depth_format != previous_depth) {
        drop_pass();
        r.samples = samples;
        if (!make_pass())
            return false;
    }
    VkPresentModeKHR modes[32], selected = VK_PRESENT_MODE_FIFO_KHR;
    uint32_t nm = 32;
    VK_OK(vkGetPhysicalDeviceSurfacePresentModesKHR(r.gpu, r.surface, &nm, modes));
    // FIFO is required by Vulkan. Prefer unconstrained presentation
    // when sync is disabled, with mailbox as a tear-free fallback.
    for (uint32_t i = 0; !r.vsync && i < nm; i++) {
        if (modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) {
            selected = modes[i];
            break;
        }
        if (modes[i] == VK_PRESENT_MODE_MAILBOX_KHR)
            selected = modes[i];
    }
    uint32_t count = cap.minImageCount + 1;
    if (cap.maxImageCount && count > cap.maxImageCount)
        count = cap.maxImageCount;
    r.can_read = (cap.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
    VkSwapchainCreateInfoKHR ci = {INFO(SWAPCHAIN_CREATE_INFO_KHR),
                                   .surface = r.surface,
                                   .minImageCount = count,
                                   .imageFormat = r.format.format,
                                   .imageColorSpace = r.format.colorSpace,
                                   .imageExtent = size,
                                   .imageArrayLayers = 1,
                                   .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                                 (r.can_read ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0),
                                   .preTransform = cap.currentTransform,
                                   .compositeAlpha =
                                       cap.supportedCompositeAlpha & (~cap.supportedCompositeAlpha + 1u),
                                   .presentMode = selected,
                                   .clipped = VK_TRUE};
    VK_OK(vkCreateSwapchainKHR(r.dev, &ci, NULL, &r.swap));
    VK_OK(vkGetSwapchainImagesKHR(r.dev, r.swap, &count, NULL));
    VkImage *images = calloc(count, sizeof(*images));
    if (!images)
        return false;
    VkResult result = vkGetSwapchainImagesKHR(r.dev, r.swap, &count, images);
    if (result != VK_SUCCESS) {
        free(images);
        return false;
    }
    r.targets = calloc(count, sizeof(*r.targets));
    if (!r.targets) {
        free(images);
        return false;
    }
    r.n = count;
    for (uint32_t i = 0; i < count; i++)
        r.targets[i].image = images[i];
    free(images);
    for (uint32_t i = 0; i < count; i++) {
        Target *t = &r.targets[i];
        VkSemaphoreCreateInfo si = {INFO(SEMAPHORE_CREATE_INFO)};
        VK_OK(vkCreateSemaphore(r.dev, &si, NULL, &t->ready));
        if (!view(t->image, r.format.format, &t->view))
            return false;
        VkImageView views[] = {resolve ? r.msaa_view : t->view, r.depth_view, t->view};
        VkFramebufferCreateInfo fb = {INFO(FRAMEBUFFER_CREATE_INFO),
                                      .renderPass = r.pass,
                                      .attachmentCount = resolve ? 3 : 2,
                                      .pAttachments = views,
                                      .width = size.width,
                                      .height = size.height,
                                      .layers = 1};
        VK_OK(vkCreateFramebuffer(r.dev, &fb, NULL, &t->fb));
    }
    SDL_Log("Vulkan %ux%u, %u images, mode %d, MSAA %ux", size.width, size.height, count, selected,
            (unsigned)r.samples);
    return true;
}

bool gpu_init(SDL_Window *w, const uint8_t *atlas) {
    if (!w || !atlas)
        return false;
    r.window = w;
    const char *setting = SDL_getenv("STARFALL_MSAA");
    r.force_single = setting && strcmp(setting, "1") == 0;
    if (!r.requested)
        r.requested = VK_SAMPLE_COUNT_4_BIT;
    int x, y;
    SDL_Vulkan_GetDrawableSize(w, &x, &y);
    if (context() && upload(atlas) && (x <= 0 || y <= 0 || resize(x, y)))
        return true;
    SDL_Log("Vulkan setup failed. %s", SDL_GetError());
    gpu_close();
    return false;
}
static bool screenshot(const char *path) {
    VK_OK(vkWaitForFences(r.dev, 1, &r.done, VK_TRUE, UINT64_MAX));
    FILE *out = fopen(path, "wb");
    if (!out)
        return false;
    unsigned w = r.size.width, h = r.size.height;
    unsigned red = r.format.format == VK_FORMAT_B8G8R8A8_UNORM ? 2 : 0;
    uint8_t *row = malloc(w * 3);
    bool ok = row && fprintf(out, "P6\n%u %u\n255\n", w, h) > 0;
    const uint8_t *p = r.capture.ptr;
    for (unsigned y = 0; y < h && ok; y++) {
        for (unsigned x = 0; x < w; x++, p += 4) {
            row[3 * x] = p[red];
            row[3 * x + 1] = p[1];
            row[3 * x + 2] = p[2 - red];
        }
        ok = fwrite(row, 3, w, out) == w;
    }
    free(row);
    return fclose(out) == 0 && ok;
}

bool gpu_frame(const Vertex *v, int count, Sky sky, const char *ppm) {
    if (count < 0 || count > MAX_VERTS || (count && !v) || !r.dev)
        return false;
    int w, h;
    SDL_Vulkan_GetDrawableSize(r.window, &w, &h);
    if (w <= 0 || h <= 0 || (SDL_GetWindowFlags(r.window) & SDL_WINDOW_MINIMIZED)) {
        SDL_Delay(16);
        return true;
    }
    if ((w != r.dw || h != r.dh || r.dirty) && !resize(w, h))
        return false;
    if (r.dirty) {
        SDL_Delay(16);
        return true;
    }
    VK_OK(vkWaitForFences(r.dev, 1, &r.done, VK_TRUE, UINT64_MAX));
    if (ppm && !r.can_read) {
        SDL_Log("Swapchain readback not supported");
        return false;
    }
    if (ppm && !r.capture.ptr &&
        !stream(&r.capture, (VkDeviceSize)r.size.width * r.size.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT))
        return false;
    uint32_t idx;
    VkResult result = vkAcquireNextImageKHR(r.dev, r.swap, UINT64_MAX, r.acquired, VK_NULL_HANDLE, &idx);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        r.dirty = true;
        return true;
    }
    if (result == VK_SUBOPTIMAL_KHR)
        r.dirty = true;
    else
        VK_OK(result);
    Target *t = &r.targets[idx];
    if (count)
        memcpy(r.vertices.ptr, v, count * sizeof(*v));
    VK_OK(vkResetCommandBuffer(r.cmd, 0));
    VkCommandBufferBeginInfo begin = {INFO(COMMAND_BUFFER_BEGIN_INFO),
                                      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_OK(vkBeginCommandBuffer(r.cmd, &begin));
    VkClearValue clears[] = {{.color = {{0, 0, 0, 1}}}, {.depthStencil = {1.f, 0}}};
    VkRenderPassBeginInfo pass = {INFO(RENDER_PASS_BEGIN_INFO), .renderPass = r.pass,
                                  .framebuffer = t->fb,         .renderArea = {{0, 0}, r.size},
                                  .clearValueCount = 2,         .pClearValues = clears};
    vkCmdBeginRenderPass(r.cmd, &pass, VK_SUBPASS_CONTENTS_INLINE);
    float scale = SDL_min(r.size.width / 1600.f, r.size.height / 900.f);
    VkViewport vp = {(r.size.width - 1600.f * scale) * .5f,
                     (r.size.height - 900.f * scale) * .5f,
                     1600.f * scale,
                     900.f * scale,
                     0,
                     1};
    VkRect2D clip = {{(int)(vp.x + .5f), (int)(vp.y + .5f)},
                     {(unsigned)(vp.width + .5f), (unsigned)(vp.height + .5f)}};
    vkCmdSetViewport(r.cmd, 0, 1, &vp);
    vkCmdSetScissor(r.cmd, 0, 1, &clip);
    vkCmdBindPipeline(r.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r.sky);
    vkCmdPushConstants(r.cmd, r.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(sky), &sky);
    vkCmdDraw(r.cmd, 3, 1, 0, 0);
    if (count) {
        VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(r.cmd, 0, 1, &r.vertices.buf, &offset);
        vkCmdBindDescriptorSets(r.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r.layout, 0, 1, &r.set, 0, NULL);
        // UI sits in submission order, but only mesh spans update depth.
        // Keep the depth buffer intact across UI gaps and adjacent meshes.
        int first = 0;
        for (int i = 0; i < mesh_count && i < MAX_MESHES; i++) {
            MeshRun run = meshes[i];
            if (run.first < first || run.count <= 0 || run.first > count - run.count)
                continue;
            if (run.first > first) {
                vkCmdBindPipeline(r.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ui);
                vkCmdDraw(r.cmd, run.first - first, 1, first, 0);
            }
            vkCmdBindPipeline(r.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, run.monitor ? r.monitor : r.mesh);
            vkCmdDraw(r.cmd, run.count, 1, run.first, 0);
            first = run.first + run.count;
        }
        if (first < count) {
            vkCmdBindPipeline(r.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ui);
            vkCmdDraw(r.cmd, count - first, 1, first, 0);
        }
    }
    vkCmdEndRenderPass(r.cmd);
    if (ppm) {
        transition(t->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                   VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        VkBufferImageCopy copy = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                                  .imageExtent = {r.size.width, r.size.height, 1}};
        vkCmdCopyImageToBuffer(r.cmd, t->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, r.capture.buf, 1,
                               &copy);
        transition(t->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                   VK_ACCESS_TRANSFER_READ_BIT, 0);
    } else {
        transition(t->image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                   VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                   VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0);
    }
    VK_OK(vkEndCommandBuffer(r.cmd));
    VkPipelineStageFlags wait = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit = {
        INFO(SUBMIT_INFO),          .waitSemaphoreCount = 1,       .pWaitSemaphores = &r.acquired,
        .pWaitDstStageMask = &wait, .commandBufferCount = 1,       .pCommandBuffers = &r.cmd,
        .signalSemaphoreCount = 1,  .pSignalSemaphores = &t->ready};
    VK_OK(vkResetFences(r.dev, 1, &r.done));
    VK_OK(vkQueueSubmit(r.queue, 1, &submit, r.done));
    VkPresentInfoKHR present = {INFO(PRESENT_INFO_KHR), .waitSemaphoreCount = 1, .pWaitSemaphores = &t->ready,
                                .swapchainCount = 1,    .pSwapchains = &r.swap,  .pImageIndices = &idx};
    result = vkQueuePresentKHR(r.queue, &present);
    if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR)
        r.dirty = true;
    else
        VK_OK(result);
    return !ppm || screenshot(ppm);
}

void gpu_close(void) {
    if (r.dev) {
        vkDeviceWaitIdle(r.dev);
        vkDestroyCommandPool(r.dev, r.pool, NULL);
        drop_targets();
        vkDestroyFence(r.dev, r.done, NULL);
        vkDestroySemaphore(r.dev, r.acquired, NULL);
        drop_pass();
        vkDestroyPipelineLayout(r.dev, r.layout, NULL);
        vkDestroyDescriptorPool(r.dev, r.descriptors, NULL);
        vkDestroyDescriptorSetLayout(r.dev, r.bindings, NULL);
        vkDestroySampler(r.dev, r.sampler, NULL);
        vkDestroyImageView(r.dev, r.font, NULL);
        vkDestroyImage(r.dev, r.atlas, NULL);
        vkFreeMemory(r.dev, r.storage, NULL);
        drop_stream(&r.vertices);
        vkDestroyDevice(r.dev, NULL);
    }
    if (r.surface)
        vkDestroySurfaceKHR(r.instance, r.surface, NULL);
    if (r.instance)
        vkDestroyInstance(r.instance, NULL);
    memset(&r, 0, sizeof(r));
}
