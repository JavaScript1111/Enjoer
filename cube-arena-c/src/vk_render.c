/*
 * Cube Arena - Vulkan renderer (Win32 platform).
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project; see vk_render.h.
 * Vulkan entry points are loaded dynamically; the only headers needed
 * are the vendored Khronos ones in src/vk/ (Apache-2.0 OR MIT).
 */
#include "vk_render.h"
#include "arena_shaders.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* All Vulkan entry points we use, loaded at runtime. */
static struct {
    PFN_vkGetInstanceProcAddr get_inst_proc;
    PFN_vkCreateInstance create_instance;
    PFN_vkDestroyInstance destroy_instance;
    PFN_vkEnumerateInstanceExtensionProperties enum_inst_ext;
    PFN_vkEnumeratePhysicalDevices enum_phys;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties get_qfam_props;
    PFN_vkGetPhysicalDeviceMemoryProperties get_mem_props;
    PFN_vkEnumerateDeviceExtensionProperties enum_dev_ext;
    PFN_vkGetPhysicalDeviceSurfaceSupportKHR get_surface_support;
    PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR get_surface_caps;
    PFN_vkGetPhysicalDeviceSurfaceFormatsKHR get_surface_formats;
    PFN_vkCreateDevice create_device;
    PFN_vkDestroyDevice destroy_device;
    PFN_vkGetDeviceQueue get_device_queue;
    PFN_vkGetDeviceProcAddr get_device_proc;
    void *create_win32_surface; /* PFN type comes from platform headers; unused here */
    PFN_vkDestroySurfaceKHR destroy_surface;
    PFN_vkCreateSwapchainKHR create_swapchain;
    PFN_vkDestroySwapchainKHR destroy_swapchain;
    PFN_vkGetSwapchainImagesKHR get_swapchain_images;
    PFN_vkCreateImageView create_image_view;
    PFN_vkDestroyImageView destroy_image_view;
    PFN_vkCreateRenderPass create_render_pass;
    PFN_vkDestroyRenderPass destroy_render_pass;
    PFN_vkCreateFramebuffer create_framebuffer;
    PFN_vkDestroyFramebuffer destroy_framebuffer;
    PFN_vkCreateShaderModule create_shader_module;
    PFN_vkDestroyShaderModule destroy_shader_module;
    PFN_vkCreateDescriptorSetLayout create_dsl;
    PFN_vkDestroyDescriptorSetLayout destroy_dsl;
    PFN_vkCreatePipelineLayout create_pipeline_layout;
    PFN_vkDestroyPipelineLayout destroy_pipeline_layout;
    PFN_vkCreateGraphicsPipelines create_graphics_pipelines;
    PFN_vkDestroyPipeline destroy_pipeline;
    PFN_vkCreateDescriptorPool create_descriptor_pool;
    PFN_vkDestroyDescriptorPool destroy_descriptor_pool;
    PFN_vkAllocateDescriptorSets allocate_descriptor_sets;
    PFN_vkUpdateDescriptorSets update_descriptor_sets;
    PFN_vkCreateBuffer create_buffer;
    PFN_vkDestroyBuffer destroy_buffer;
    PFN_vkAllocateMemory allocate_memory;
    PFN_vkFreeMemory free_memory;
    PFN_vkBindBufferMemory bind_buffer_memory;
    PFN_vkMapMemory map_memory;
    PFN_vkUnmapMemory unmap_memory;
    PFN_vkGetBufferMemoryRequirements get_buffer_mem_req;
    PFN_vkCreateImage create_image;
    PFN_vkDestroyImage destroy_image;
    PFN_vkBindImageMemory bind_image_memory;
    PFN_vkGetImageMemoryRequirements get_image_mem_req;
    PFN_vkCreateSampler create_sampler;
    PFN_vkDestroySampler destroy_sampler;
    PFN_vkCreateCommandPool create_command_pool;
    PFN_vkDestroyCommandPool destroy_command_pool;
    PFN_vkAllocateCommandBuffers allocate_command_buffers;
    PFN_vkResetCommandBuffer reset_command_buffer;
    PFN_vkBeginCommandBuffer begin_command_buffer;
    PFN_vkEndCommandBuffer end_command_buffer;
    PFN_vkCmdBeginRenderPass cmd_begin_render_pass;
    PFN_vkCmdEndRenderPass cmd_end_render_pass;
    PFN_vkCmdBindPipeline cmd_bind_pipeline;
    PFN_vkCmdBindVertexBuffers cmd_bind_vertex_buffers;
    PFN_vkCmdBindDescriptorSets cmd_bind_descriptor_sets;
    PFN_vkCmdPushConstants cmd_push_constants;
    PFN_vkCmdDraw cmd_draw;
    PFN_vkCmdSetViewport cmd_set_viewport;
    PFN_vkCmdSetScissor cmd_set_scissor;
    PFN_vkCmdCopyBufferToImage cmd_copy_buffer_to_image;
    PFN_vkCmdPipelineBarrier cmd_pipeline_barrier;
    PFN_vkCreateSemaphore create_semaphore;
    PFN_vkDestroySemaphore destroy_semaphore;
    PFN_vkCreateFence create_fence;
    PFN_vkDestroyFence destroy_fence;
    PFN_vkWaitForFences wait_for_fences;
    PFN_vkResetFences reset_fences;
    PFN_vkAcquireNextImageKHR acquire_next_image;
    PFN_vkQueueSubmit queue_submit;
    PFN_vkQueuePresentKHR queue_present;
    PFN_vkDeviceWaitIdle device_wait_idle;
} g_vk;

struct CARender {
    PFN_vkGetInstanceProcAddr get_inst_proc;
    VkInstance inst;
    VkSurfaceKHR surface;
    VkPhysicalDevice phys;
    VkDevice dev;
    VkQueue queue;
    uint32_t queue_family;

    VkFormat color_format;
    VkColorSpaceKHR color_space;
    VkSwapchainKHR swap;
    VkExtent2D extent;
    uint32_t image_count;
    VkImage *images;
    VkImageView *views;
    VkFramebuffer *fbs;

    VkRenderPass pass;
    VkPipelineLayout layout_solid;
    VkPipelineLayout layout_image;
    VkPipeline pipe_solid;
    VkPipeline pipe_image;

    VkDescriptorSetLayout dsl;
    VkDescriptorPool dpool;
    VkDescriptorSet dset;

    VkBuffer vbuf;
    VkDeviceMemory vmem;
    void *vmap;

    VkImage hud_img;
    VkDeviceMemory hud_mem;
    VkImageView hud_view;
    VkSampler sampler;
    VkBuffer hud_stage;
    VkDeviceMemory hud_stage_mem;
    int hud_in_shader_layout;

    VkCommandPool cmdpool;
    VkCommandBuffer cmd;
    VkSemaphore image_ready;
    VkSemaphore render_done;
    VkFence fence;

    int fb_w, fb_h;       /* HUD texture size */
    int desired_w, desired_h;
    int need_recreate;
};

#define VK_OK_OR_FALSE(result) ((result) == VK_SUCCESS)

static int ext_has(const VkExtensionProperties *list, uint32_t n, const char *name) {
    uint32_t i;
    for (i = 0; i < n; i++)
        if (strcmp(list[i].extensionName, name) == 0) return 1;
    return 0;
}

static uint32_t find_mem_type(CARender *r, uint32_t type_bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp;
    uint32_t i;
    g_vk.get_mem_props(r->phys, &mp);
    for (i = 0; i < mp.memoryTypeCount; i++) {
        if ((type_bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props)
            return i;
    }
    return 0xFFFFFFFFu;
}

static void *load_dev(CARender *r, const char *name) {
    return (void *)r->get_inst_proc(r->inst, name);
}

static int make_buffer(CARender *r, VkDeviceSize size, VkBufferUsageFlags usage,
                       VkMemoryPropertyFlags props, VkBuffer *buf,
                       VkDeviceMemory *mem, void **mapped) {
    VkBufferCreateInfo bci;
    VkMemoryRequirements req;
    VkMemoryAllocateInfo ai;
    uint32_t mt;
    memset(&bci, 0, sizeof(bci));
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = size;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (!VK_OK_OR_FALSE(g_vk.create_buffer(r->dev, &bci, NULL, buf))) return 0;
    g_vk.get_buffer_mem_req(r->dev, *buf, &req);
    mt = find_mem_type(r, req.memoryTypeBits, props);
    if (mt == 0xFFFFFFFFu) return 0;
    memset(&ai, 0, sizeof(ai));
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = mt;
    if (!VK_OK_OR_FALSE(g_vk.allocate_memory(r->dev, &ai, NULL, mem))) return 0;
    if (!VK_OK_OR_FALSE(g_vk.bind_buffer_memory(r->dev, *buf, *mem, 0))) return 0;
    if (mapped) {
        if (!VK_OK_OR_FALSE(g_vk.map_memory(r->dev, *mem, 0, size, 0, mapped))) return 0;
    }
    return 1;
}

static void destroy_swapchain_resources(CARender *r) {
    uint32_t i;
    if (!r->fbs || !r->views || !r->images) return;
    for (i = 0; i < r->image_count; i++) {
        if (r->fbs[i]) g_vk.destroy_framebuffer(r->dev, r->fbs[i], NULL);
        if (r->views[i]) g_vk.destroy_image_view(r->dev, r->views[i], NULL);
    }
    if (r->swap) g_vk.destroy_swapchain(r->dev, r->swap, NULL);
    free(r->fbs); free(r->views); free(r->images);
    r->fbs = NULL; r->views = NULL; r->images = NULL;
    r->swap = VK_NULL_HANDLE;
    r->image_count = 0;
}

static void destroy_semaphores(CARender *r) {
    if (r->image_ready) { g_vk.destroy_semaphore(r->dev, r->image_ready, NULL); r->image_ready = VK_NULL_HANDLE; }
    if (r->render_done) { g_vk.destroy_semaphore(r->dev, r->render_done, NULL); r->render_done = VK_NULL_HANDLE; }
}

static int make_semaphores(CARender *r) {
    VkSemaphoreCreateInfo ci;
    destroy_semaphores(r);
    memset(&ci, 0, sizeof(ci));
    ci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    if (!VK_OK_OR_FALSE(g_vk.create_semaphore(r->dev, &ci, NULL, &r->image_ready))) return 0;
    if (!VK_OK_OR_FALSE(g_vk.create_semaphore(r->dev, &ci, NULL, &r->render_done))) return 0;
    return 1;
}

static int make_swapchain(CARender *r) {
    VkSurfaceCapabilitiesKHR caps;
    uint32_t fmt_count = 0, mode_count = 0, i;
    VkSurfaceFormatKHR *formats = NULL;
    VkPresentModeKHR *modes = NULL;
    VkSurfaceFormatKHR chosen;
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    VkCompositeAlphaFlagBitsKHR composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    VkSwapchainCreateInfoKHR sci;
    uint32_t img_count;

    memset(&caps, 0, sizeof(caps));
    g_vk.get_surface_caps(r->phys, r->surface, &caps);
    g_vk.get_surface_formats(r->phys, r->surface, &fmt_count, NULL);
    if (fmt_count == 0) return 0;
    formats = (VkSurfaceFormatKHR *)malloc(fmt_count * sizeof(VkSurfaceFormatKHR));
    if (!formats) return 0;
    g_vk.get_surface_formats(r->phys, r->surface, &fmt_count, formats);
    chosen = formats[0];
    for (i = 0; i < fmt_count; i++) {
        if (formats[i].format == VK_FORMAT_B8G8R8A8_UNORM &&
            formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { chosen = formats[i]; break; }
    }
    if (chosen.format != VK_FORMAT_B8G8R8A8_UNORM) {
        for (i = 0; i < fmt_count; i++) {
            if (formats[i].format == VK_FORMAT_B8G8R8A8_UNORM ||
                formats[i].format == VK_FORMAT_R8G8B8A8_UNORM) { chosen = formats[i]; break; }
        }
    }
    free(formats);

    {
        /* Present modes are queried through the surface caps helper via
         * vkGetPhysicalDeviceSurfacePresentModesKHR loaded on demand. */
        PFN_vkGetPhysicalDeviceSurfacePresentModesKHR get_modes =
            (PFN_vkGetPhysicalDeviceSurfacePresentModesKHR)load_dev(r, "vkGetPhysicalDeviceSurfacePresentModesKHR");
        if (get_modes) {
            get_modes(r->phys, r->surface, &mode_count, NULL);
            if (mode_count) {
                modes = (VkPresentModeKHR *)malloc(mode_count * sizeof(VkPresentModeKHR));
                if (modes) {
                    get_modes(r->phys, r->surface, &mode_count, modes);
                    for (i = 0; i < mode_count; i++)
                        if (modes[i] == VK_PRESENT_MODE_MAILBOX_KHR) present_mode = modes[i];
                    free(modes);
                }
            }
        }
    }

    if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
        composite = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    else if (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR)
        composite = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    else
        composite = (VkCompositeAlphaFlagBitsKHR)caps.supportedCompositeAlpha;

    img_count = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && img_count > caps.maxImageCount) img_count = caps.maxImageCount;

    memset(&sci, 0, sizeof(sci));
    sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface = r->surface;
    sci.minImageCount = img_count;
    sci.imageFormat = chosen.format;
    sci.imageColorSpace = chosen.colorSpace;
    if (caps.currentExtent.width != 0xFFFFFFFFu) {
        sci.imageExtent = caps.currentExtent;
    } else {
        sci.imageExtent.width = (uint32_t)(r->desired_w > 0 ? r->desired_w : r->fb_w);
        sci.imageExtent.height = (uint32_t)(r->desired_h > 0 ? r->desired_h : r->fb_h);
        if (sci.imageExtent.width < caps.minImageExtent.width) sci.imageExtent.width = caps.minImageExtent.width;
        if (sci.imageExtent.width > caps.maxImageExtent.width) sci.imageExtent.width = caps.maxImageExtent.width;
        if (sci.imageExtent.height < caps.minImageExtent.height) sci.imageExtent.height = caps.minImageExtent.height;
        if (sci.imageExtent.height > caps.maxImageExtent.height) sci.imageExtent.height = caps.maxImageExtent.height;
    }
    sci.imageArrayLayers = 1;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sci.preTransform = caps.currentTransform;
    sci.compositeAlpha = composite;
    sci.presentMode = present_mode;
    sci.clipped = VK_TRUE;
    sci.oldSwapchain = VK_NULL_HANDLE;
    if (!VK_OK_OR_FALSE(g_vk.create_swapchain(r->dev, &sci, NULL, &r->swap))) return 0;

    r->color_format = chosen.format;
    r->color_space = chosen.colorSpace;
    r->extent = sci.imageExtent;

    g_vk.get_swapchain_images(r->dev, r->swap, &r->image_count, NULL);
    r->images = (VkImage *)malloc(r->image_count * sizeof(VkImage));
    r->views = (VkImageView *)calloc(r->image_count, sizeof(VkImageView));
    r->fbs = (VkFramebuffer *)calloc(r->image_count, sizeof(VkFramebuffer));
    if (!r->images || !r->views || !r->fbs) return 0;
    g_vk.get_swapchain_images(r->dev, r->swap, &r->image_count, r->images);

    for (i = 0; i < r->image_count; i++) {
        VkImageViewCreateInfo vi;
        VkFramebufferCreateInfo fi;
        memset(&vi, 0, sizeof(vi));
        vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vi.image = r->images[i];
        vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vi.format = r->color_format;
        vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        vi.subresourceRange.baseMipLevel = 0;
        vi.subresourceRange.levelCount = 1;
        vi.subresourceRange.baseArrayLayer = 0;
        vi.subresourceRange.layerCount = 1;
        if (!VK_OK_OR_FALSE(g_vk.create_image_view(r->dev, &vi, NULL, &r->views[i]))) return 0;
        memset(&fi, 0, sizeof(fi));
        fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fi.renderPass = r->pass;
        fi.attachmentCount = 1;
        fi.pAttachments = &r->views[i];
        fi.width = r->extent.width;
        fi.height = r->extent.height;
        fi.layers = 1;
        if (!VK_OK_OR_FALSE(g_vk.create_framebuffer(r->dev, &fi, NULL, &r->fbs[i]))) return 0;
    }
    return 1;
}

static int make_render_pass(CARender *r) {
    VkAttachmentDescription att;
    VkAttachmentReference refs[1];
    VkSubpassDescription sub;
    VkSubpassDependency dep;
    VkRenderPassCreateInfo ci;
    memset(&att, 0, sizeof(att));
    att.format = r->color_format;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    refs[0].attachment = 0;
    refs[0].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    memset(&sub, 0, sizeof(sub));
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = refs;
    memset(&dep, 0, sizeof(dep));
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.srcAccessMask = 0;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    memset(&ci, 0, sizeof(ci));
    ci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    ci.attachmentCount = 1;
    ci.pAttachments = &att;
    ci.subpassCount = 1;
    ci.pSubpasses = &sub;
    ci.dependencyCount = 1;
    ci.pDependencies = &dep;
    return VK_OK_OR_FALSE(g_vk.create_render_pass(r->dev, &ci, NULL, &r->pass));
}

static int make_pipeline(CARender *r, const uint32_t *frag_code, size_t frag_words,
                           int textured, VkPipeline *out) {
    VkShaderModuleCreateInfo smi;
    VkShaderModule vert_mod = VK_NULL_HANDLE, frag_mod = VK_NULL_HANDLE;
    VkPipelineShaderStageCreateInfo stages[2];
    VkVertexInputBindingDescription binding;
    VkVertexInputAttributeDescription attrs[3];
    VkPipelineVertexInputStateCreateInfo vi;
    VkPipelineInputAssemblyStateCreateInfo ia;
    VkPipelineViewportStateCreateInfo vp;
    VkPipelineRasterizationStateCreateInfo rs;
    VkPipelineMultisampleStateCreateInfo ms;
    VkPipelineDepthStencilStateCreateInfo dss;
    VkPipelineColorBlendAttachmentState cb;
    VkPipelineColorBlendStateCreateInfo cbs;
    VkDynamicState dyn[2];
    VkPipelineDynamicStateCreateInfo dy;
    VkGraphicsPipelineCreateInfo pi;
    VkPushConstantRange push;
    VkPipelineLayoutCreateInfo li;
    int ok = 0;

    memset(&smi, 0, sizeof(smi));
    smi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smi.codeSize = ARENA_SPIRV_SPRITE_VERT_WORDS * sizeof(uint32_t);
    smi.pCode = arena_spirv_sprite_vert;
    if (!VK_OK_OR_FALSE(g_vk.create_shader_module(r->dev, &smi, NULL, &vert_mod))) goto done;
    smi.codeSize = frag_words * sizeof(uint32_t);
    smi.pCode = frag_code;
    if (!VK_OK_OR_FALSE(g_vk.create_shader_module(r->dev, &smi, NULL, &frag_mod))) goto done;

    memset(stages, 0, sizeof(stages));
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vert_mod;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = frag_mod;
    stages[1].pName = "main";

    binding.binding = 0;
    binding.stride = sizeof(CAVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    attrs[0].location = 0; attrs[0].binding = 0;
    attrs[0].format = VK_FORMAT_R32G32_SFLOAT; attrs[0].offset = 0;
    attrs[1].location = 1; attrs[1].binding = 0;
    attrs[1].format = VK_FORMAT_R32G32_SFLOAT;
    attrs[1].offset = (uint32_t)offsetof(CAVertex, u);
    attrs[2].location = 2; attrs[2].binding = 0;
    attrs[2].format = VK_FORMAT_R8G8B8A8_UNORM;
    attrs[2].offset = (uint32_t)offsetof(CAVertex, r);

    memset(&vi, 0, sizeof(vi));
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &binding;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = attrs;

    memset(&ia, 0, sizeof(ia));
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    memset(&vp, 0, sizeof(vp));
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount = 1;
    vp.scissorCount = 1;

    memset(&rs, 0, sizeof(rs));
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1.0f;

    memset(&ms, 0, sizeof(ms));
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    memset(&dss, 0, sizeof(dss));
    dss.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    dss.depthTestEnable = VK_FALSE;
    dss.depthWriteEnable = VK_FALSE;

    memset(&cb, 0, sizeof(cb));
    cb.blendEnable = VK_TRUE;
    cb.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    cb.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cb.colorBlendOp = VK_BLEND_OP_ADD;
    cb.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    cb.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cb.alphaBlendOp = VK_BLEND_OP_ADD;
    cb.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    memset(&cbs, 0, sizeof(cbs));
    cbs.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cbs.attachmentCount = 1;
    cbs.pAttachments = &cb;

    dyn[0] = VK_DYNAMIC_STATE_VIEWPORT;
    dyn[1] = VK_DYNAMIC_STATE_SCISSOR;
    memset(&dy, 0, sizeof(dy));
    dy.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dy.dynamicStateCount = 2;
    dy.pDynamicStates = dyn;

    push.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    push.offset = 0;
    push.size = 16;

    memset(&li, 0, sizeof(li));
    li.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    li.pushConstantRangeCount = 1;
    li.pPushConstantRanges = &push;
    if (textured) {
        li.setLayoutCount = 1;
        li.pSetLayouts = &r->dsl;
    }
    if (!VK_OK_OR_FALSE(g_vk.create_pipeline_layout(r->dev, &li, NULL,
                       textured ? &r->layout_image : &r->layout_solid))) goto done;

    memset(&pi, 0, sizeof(pi));
    pi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pi.stageCount = 2;
    pi.pStages = stages;
    pi.pVertexInputState = &vi;
    pi.pInputAssemblyState = &ia;
    pi.pViewportState = &vp;
    pi.pRasterizationState = &rs;
    pi.pMultisampleState = &ms;
    pi.pDepthStencilState = &dss;
    pi.pColorBlendState = &cbs;
    pi.pDynamicState = &dy;
    pi.layout = textured ? r->layout_image : r->layout_solid;
    pi.renderPass = r->pass;
    pi.subpass = 0;
    if (!VK_OK_OR_FALSE(g_vk.create_graphics_pipelines(r->dev, VK_NULL_HANDLE, 1, &pi, NULL, out))) goto done;
    ok = 1;
done:
    if (vert_mod) g_vk.destroy_shader_module(r->dev, vert_mod, NULL);
    if (frag_mod) g_vk.destroy_shader_module(r->dev, frag_mod, NULL);
    return ok;
}

static int make_hud_resources(CARender *r) {
    VkImageCreateInfo ii;
    VkMemoryRequirements req;
    VkMemoryAllocateInfo ai;
    VkImageViewCreateInfo vi;
    VkSamplerCreateInfo si;
    VkDeviceSize stage_size = (VkDeviceSize)r->fb_w * (VkDeviceSize)r->fb_h * 4u;
    uint32_t mt;

    memset(&ii, 0, sizeof(ii));
    ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = VK_FORMAT_B8G8R8A8_UNORM;
    ii.extent.width = (uint32_t)r->fb_w;
    ii.extent.height = (uint32_t)r->fb_h;
    ii.extent.depth = 1;
    ii.mipLevels = 1;
    ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ii.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (!VK_OK_OR_FALSE(g_vk.create_image(r->dev, &ii, NULL, &r->hud_img))) return 0;
    g_vk.get_image_mem_req(r->dev, r->hud_img, &req);
    mt = find_mem_type(r, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt == 0xFFFFFFFFu) return 0;
    memset(&ai, 0, sizeof(ai));
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = mt;
    if (!VK_OK_OR_FALSE(g_vk.allocate_memory(r->dev, &ai, NULL, &r->hud_mem))) return 0;
    if (!VK_OK_OR_FALSE(g_vk.bind_image_memory(r->dev, r->hud_img, r->hud_mem, 0))) return 0;

    memset(&vi, 0, sizeof(vi));
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = r->hud_img;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = VK_FORMAT_B8G8R8A8_UNORM;
    vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    vi.subresourceRange.baseMipLevel = 0;
    vi.subresourceRange.levelCount = 1;
    vi.subresourceRange.baseArrayLayer = 0;
    vi.subresourceRange.layerCount = 1;
    if (!VK_OK_OR_FALSE(g_vk.create_image_view(r->dev, &vi, NULL, &r->hud_view))) return 0;

    memset(&si, 0, sizeof(si));
    si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    si.magFilter = VK_FILTER_LINEAR;
    si.minFilter = VK_FILTER_LINEAR;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    si.maxAnisotropy = 1.0f;
    si.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    if (!VK_OK_OR_FALSE(g_vk.create_sampler(r->dev, &si, NULL, &r->sampler))) return 0;

    if (!make_buffer(r, stage_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     &r->hud_stage, &r->hud_stage_mem, NULL)) return 0;
    return 1;
}

static int load_all_instance_funcs(CARender *r) {
    void *p;
    p = (void *)r->get_inst_proc(NULL, "vkCreateInstance");
    if (!p) return 0;
    g_vk.create_instance = (PFN_vkCreateInstance)p;
    g_vk.destroy_instance = (PFN_vkDestroyInstance)(void *)r->get_inst_proc(NULL, "vkDestroyInstance");
    g_vk.enum_inst_ext = (PFN_vkEnumerateInstanceExtensionProperties)(void *)r->get_inst_proc(NULL, "vkEnumerateInstanceExtensionProperties");
    g_vk.enum_phys = (PFN_vkEnumeratePhysicalDevices)(void *)r->get_inst_proc(NULL, "vkEnumeratePhysicalDevices");
    g_vk.get_qfam_props = (PFN_vkGetPhysicalDeviceQueueFamilyProperties)(void *)r->get_inst_proc(NULL, "vkGetPhysicalDeviceQueueFamilyProperties");
    g_vk.get_mem_props = (PFN_vkGetPhysicalDeviceMemoryProperties)(void *)r->get_inst_proc(NULL, "vkGetPhysicalDeviceMemoryProperties");
    g_vk.enum_dev_ext = (PFN_vkEnumerateDeviceExtensionProperties)(void *)r->get_inst_proc(NULL, "vkEnumerateDeviceExtensionProperties");
    g_vk.get_surface_caps = (PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)(void *)r->get_inst_proc(NULL, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    g_vk.get_surface_formats = (PFN_vkGetPhysicalDeviceSurfaceFormatsKHR)(void *)r->get_inst_proc(NULL, "vkGetPhysicalDeviceSurfaceFormatsKHR");
    g_vk.get_surface_support = (PFN_vkGetPhysicalDeviceSurfaceSupportKHR)(void *)r->get_inst_proc(NULL, "vkGetPhysicalDeviceSurfaceSupportKHR");
    g_vk.destroy_surface = (PFN_vkDestroySurfaceKHR)(void *)r->get_inst_proc(NULL, "vkDestroySurfaceKHR");
    g_vk.create_win32_surface = r->get_inst_proc(NULL, "vkCreateWin32SurfaceKHR");
    g_vk.create_device = (PFN_vkCreateDevice)(void *)r->get_inst_proc(NULL, "vkCreateDevice");
    return g_vk.destroy_instance && g_vk.enum_phys && g_vk.get_qfam_props &&
           g_vk.get_mem_props && g_vk.enum_dev_ext && g_vk.get_surface_caps &&
           g_vk.get_surface_formats && g_vk.destroy_surface && g_vk.create_device;
}

static int load_device_funcs(CARender *r) {
    PFN_vkGetDeviceProcAddr get_dev = (PFN_vkGetDeviceProcAddr)(void *)r->get_inst_proc(r->inst, "vkGetDeviceProcAddr");
    if (!get_dev) return 0;
    g_vk.get_device_queue = (PFN_vkGetDeviceQueue)(void *)get_dev(r->dev, "vkGetDeviceQueue");
    g_vk.destroy_device = (PFN_vkDestroyDevice)(void *)get_dev(r->dev, "vkDestroyDevice");
    g_vk.create_swapchain = (PFN_vkCreateSwapchainKHR)(void *)get_dev(r->dev, "vkCreateSwapchainKHR");
    g_vk.destroy_swapchain = (PFN_vkDestroySwapchainKHR)(void *)get_dev(r->dev, "vkDestroySwapchainKHR");
    g_vk.get_swapchain_images = (PFN_vkGetSwapchainImagesKHR)(void *)get_dev(r->dev, "vkGetSwapchainImagesKHR");
    g_vk.create_image_view = (PFN_vkCreateImageView)(void *)get_dev(r->dev, "vkCreateImageView");
    g_vk.destroy_image_view = (PFN_vkDestroyImageView)(void *)get_dev(r->dev, "vkDestroyImageView");
    g_vk.create_render_pass = (PFN_vkCreateRenderPass)(void *)get_dev(r->dev, "vkCreateRenderPass");
    g_vk.destroy_render_pass = (PFN_vkDestroyRenderPass)(void *)get_dev(r->dev, "vkDestroyRenderPass");
    g_vk.create_framebuffer = (PFN_vkCreateFramebuffer)(void *)get_dev(r->dev, "vkCreateFramebuffer");
    g_vk.destroy_framebuffer = (PFN_vkDestroyFramebuffer)(void *)get_dev(r->dev, "vkDestroyFramebuffer");
    g_vk.create_shader_module = (PFN_vkCreateShaderModule)(void *)get_dev(r->dev, "vkCreateShaderModule");
    g_vk.destroy_shader_module = (PFN_vkDestroyShaderModule)(void *)get_dev(r->dev, "vkDestroyShaderModule");
    g_vk.create_dsl = (PFN_vkCreateDescriptorSetLayout)(void *)get_dev(r->dev, "vkCreateDescriptorSetLayout");
    g_vk.destroy_dsl = (PFN_vkDestroyDescriptorSetLayout)(void *)get_dev(r->dev, "vkDestroyDescriptorSetLayout");
    g_vk.create_pipeline_layout = (PFN_vkCreatePipelineLayout)(void *)get_dev(r->dev, "vkCreatePipelineLayout");
    g_vk.destroy_pipeline_layout = (PFN_vkDestroyPipelineLayout)(void *)get_dev(r->dev, "vkDestroyPipelineLayout");
    g_vk.create_graphics_pipelines = (PFN_vkCreateGraphicsPipelines)(void *)get_dev(r->dev, "vkCreateGraphicsPipelines");
    g_vk.destroy_pipeline = (PFN_vkDestroyPipeline)(void *)get_dev(r->dev, "vkDestroyPipeline");
    g_vk.create_descriptor_pool = (PFN_vkCreateDescriptorPool)(void *)get_dev(r->dev, "vkCreateDescriptorPool");
    g_vk.destroy_descriptor_pool = (PFN_vkDestroyDescriptorPool)(void *)get_dev(r->dev, "vkDestroyDescriptorPool");
    g_vk.allocate_descriptor_sets = (PFN_vkAllocateDescriptorSets)(void *)get_dev(r->dev, "vkAllocateDescriptorSets");
    g_vk.update_descriptor_sets = (PFN_vkUpdateDescriptorSets)(void *)get_dev(r->dev, "vkUpdateDescriptorSets");
    g_vk.create_buffer = (PFN_vkCreateBuffer)(void *)get_dev(r->dev, "vkCreateBuffer");
    g_vk.destroy_buffer = (PFN_vkDestroyBuffer)(void *)get_dev(r->dev, "vkDestroyBuffer");
    g_vk.allocate_memory = (PFN_vkAllocateMemory)(void *)get_dev(r->dev, "vkAllocateMemory");
    g_vk.free_memory = (PFN_vkFreeMemory)(void *)get_dev(r->dev, "vkFreeMemory");
    g_vk.bind_buffer_memory = (PFN_vkBindBufferMemory)(void *)get_dev(r->dev, "vkBindBufferMemory");
    g_vk.map_memory = (PFN_vkMapMemory)(void *)get_dev(r->dev, "vkMapMemory");
    g_vk.unmap_memory = (PFN_vkUnmapMemory)(void *)get_dev(r->dev, "vkUnmapMemory");
    g_vk.get_buffer_mem_req = (PFN_vkGetBufferMemoryRequirements)(void *)get_dev(r->dev, "vkGetBufferMemoryRequirements");
    g_vk.create_image = (PFN_vkCreateImage)(void *)get_dev(r->dev, "vkCreateImage");
    g_vk.destroy_image = (PFN_vkDestroyImage)(void *)get_dev(r->dev, "vkDestroyImage");
    g_vk.bind_image_memory = (PFN_vkBindImageMemory)(void *)get_dev(r->dev, "vkBindImageMemory");
    g_vk.get_image_mem_req = (PFN_vkGetImageMemoryRequirements)(void *)get_dev(r->dev, "vkGetImageMemoryRequirements");
    g_vk.create_sampler = (PFN_vkCreateSampler)(void *)get_dev(r->dev, "vkCreateSampler");
    g_vk.destroy_sampler = (PFN_vkDestroySampler)(void *)get_dev(r->dev, "vkDestroySampler");
    g_vk.create_command_pool = (PFN_vkCreateCommandPool)(void *)get_dev(r->dev, "vkCreateCommandPool");
    g_vk.destroy_command_pool = (PFN_vkDestroyCommandPool)(void *)get_dev(r->dev, "vkDestroyCommandPool");
    g_vk.allocate_command_buffers = (PFN_vkAllocateCommandBuffers)(void *)get_dev(r->dev, "vkAllocateCommandBuffers");
    g_vk.reset_command_buffer = (PFN_vkResetCommandBuffer)(void *)get_dev(r->dev, "vkResetCommandBuffer");
    g_vk.begin_command_buffer = (PFN_vkBeginCommandBuffer)(void *)get_dev(r->dev, "vkBeginCommandBuffer");
    g_vk.end_command_buffer = (PFN_vkEndCommandBuffer)(void *)get_dev(r->dev, "vkEndCommandBuffer");
    g_vk.cmd_begin_render_pass = (PFN_vkCmdBeginRenderPass)(void *)get_dev(r->dev, "vkCmdBeginRenderPass");
    g_vk.cmd_end_render_pass = (PFN_vkCmdEndRenderPass)(void *)get_dev(r->dev, "vkCmdEndRenderPass");
    g_vk.cmd_bind_pipeline = (PFN_vkCmdBindPipeline)(void *)get_dev(r->dev, "vkCmdBindPipeline");
    g_vk.cmd_bind_vertex_buffers = (PFN_vkCmdBindVertexBuffers)(void *)get_dev(r->dev, "vkCmdBindVertexBuffers");
    g_vk.cmd_bind_descriptor_sets = (PFN_vkCmdBindDescriptorSets)(void *)get_dev(r->dev, "vkCmdBindDescriptorSets");
    g_vk.cmd_push_constants = (PFN_vkCmdPushConstants)(void *)get_dev(r->dev, "vkCmdPushConstants");
    g_vk.cmd_draw = (PFN_vkCmdDraw)(void *)get_dev(r->dev, "vkCmdDraw");
    g_vk.cmd_set_viewport = (PFN_vkCmdSetViewport)(void *)get_dev(r->dev, "vkCmdSetViewport");
    g_vk.cmd_set_scissor = (PFN_vkCmdSetScissor)(void *)get_dev(r->dev, "vkCmdSetScissor");
    g_vk.cmd_copy_buffer_to_image = (PFN_vkCmdCopyBufferToImage)(void *)get_dev(r->dev, "vkCmdCopyBufferToImage");
    g_vk.cmd_pipeline_barrier = (PFN_vkCmdPipelineBarrier)(void *)get_dev(r->dev, "vkCmdPipelineBarrier");
    g_vk.create_semaphore = (PFN_vkCreateSemaphore)(void *)get_dev(r->dev, "vkCreateSemaphore");
    g_vk.destroy_semaphore = (PFN_vkDestroySemaphore)(void *)get_dev(r->dev, "vkDestroySemaphore");
    g_vk.create_fence = (PFN_vkCreateFence)(void *)get_dev(r->dev, "vkCreateFence");
    g_vk.destroy_fence = (PFN_vkDestroyFence)(void *)get_dev(r->dev, "vkDestroyFence");
    g_vk.wait_for_fences = (PFN_vkWaitForFences)(void *)get_dev(r->dev, "vkWaitForFences");
    g_vk.reset_fences = (PFN_vkResetFences)(void *)get_dev(r->dev, "vkResetFences");
    g_vk.acquire_next_image = (PFN_vkAcquireNextImageKHR)(void *)get_dev(r->dev, "vkAcquireNextImageKHR");
    g_vk.queue_submit = (PFN_vkQueueSubmit)(void *)get_dev(r->dev, "vkQueueSubmit");
    g_vk.queue_present = (PFN_vkQueuePresentKHR)(void *)get_dev(r->dev, "vkQueuePresentKHR");
    g_vk.device_wait_idle = (PFN_vkDeviceWaitIdle)(void *)get_dev(r->dev, "vkDeviceWaitIdle");
    return g_vk.get_device_queue && g_vk.create_swapchain && g_vk.create_render_pass &&
           g_vk.create_graphics_pipelines && g_vk.create_buffer && g_vk.create_image &&
           g_vk.create_command_pool && g_vk.acquire_next_image && g_vk.queue_submit &&
           g_vk.queue_present && g_vk.cmd_draw && g_vk.cmd_set_viewport &&
           g_vk.cmd_set_scissor && g_vk.wait_for_fences;
}

void ca_vk_destroy(CARender *r) {
    if (!r) return;
    if (r->dev && g_vk.device_wait_idle) g_vk.device_wait_idle(r->dev);
    destroy_swapchain_resources(r);
    destroy_semaphores(r);
    if (r->fence && g_vk.destroy_fence) g_vk.destroy_fence(r->dev, r->fence, NULL);
    if (r->cmdpool && g_vk.destroy_command_pool) g_vk.destroy_command_pool(r->dev, r->cmdpool, NULL);
    if (r->pipe_solid && g_vk.destroy_pipeline) g_vk.destroy_pipeline(r->dev, r->pipe_solid, NULL);
    if (r->pipe_image && g_vk.destroy_pipeline) g_vk.destroy_pipeline(r->dev, r->pipe_image, NULL);
    if (r->layout_solid && g_vk.destroy_pipeline_layout) g_vk.destroy_pipeline_layout(r->dev, r->layout_solid, NULL);
    if (r->layout_image && g_vk.destroy_pipeline_layout) g_vk.destroy_pipeline_layout(r->dev, r->layout_image, NULL);
    if (r->pass && g_vk.destroy_render_pass) g_vk.destroy_render_pass(r->dev, r->pass, NULL);
    if (r->dpool && g_vk.destroy_descriptor_pool) g_vk.destroy_descriptor_pool(r->dev, r->dpool, NULL);
    if (r->dsl && g_vk.destroy_dsl) g_vk.destroy_dsl(r->dev, r->dsl, NULL);
    if (r->sampler && g_vk.destroy_sampler) g_vk.destroy_sampler(r->dev, r->sampler, NULL);
    if (r->hud_view && g_vk.destroy_image_view) g_vk.destroy_image_view(r->dev, r->hud_view, NULL);
    if (r->hud_img && g_vk.destroy_image) g_vk.destroy_image(r->dev, r->hud_img, NULL);
    if (r->hud_mem && g_vk.free_memory) g_vk.free_memory(r->dev, r->hud_mem, NULL);
    if (r->hud_stage && g_vk.destroy_buffer) g_vk.destroy_buffer(r->dev, r->hud_stage, NULL);
    if (r->hud_stage_mem && g_vk.free_memory) g_vk.free_memory(r->dev, r->hud_stage_mem, NULL);
    if (r->vbuf && g_vk.destroy_buffer) g_vk.destroy_buffer(r->dev, r->vbuf, NULL);
    if (r->vmem) {
        if (r->vmap && g_vk.unmap_memory) g_vk.unmap_memory(r->dev, r->vmem);
        if (g_vk.free_memory) g_vk.free_memory(r->dev, r->vmem, NULL);
    }
    if (r->dev && g_vk.destroy_device) g_vk.destroy_device(r->dev, NULL);
    if (r->surface && g_vk.destroy_surface) g_vk.destroy_surface(r->inst, r->surface, NULL);
    if (r->inst && g_vk.destroy_instance) g_vk.destroy_instance(r->inst, NULL);
    free(r);
}

CARender *ca_vk_create(CAProcAddrFn proc_addr, void *proc_user,
                       CASurfaceFn make_surface, void *window, void *surface_user,
                       int width, int height) {
    CARender *r;
    VkApplicationInfo app;
    VkInstanceCreateInfo ici;
    VkExtensionProperties *inst_exts = NULL;
    uint32_t inst_ext_count = 0, i;
    const char *enabled[8];
    uint32_t enabled_count = 0;
    VkPhysicalDevice *phys_list = NULL;
    uint32_t phys_count = 0;
    int picked = -1;
    uint32_t picked_family = 0;
    VkDeviceQueueCreateInfo qci;
    VkExtensionProperties *dev_exts = NULL;
    uint32_t dev_ext_count = 0;
    const char *dev_enabled[4];
    uint32_t dev_enabled_count = 0;
    VkDeviceCreateInfo dci;
    VkDescriptorSetLayoutBinding dslb;
    VkDescriptorSetLayoutCreateInfo dsli;
    VkDescriptorPoolSize pool_size;
    VkDescriptorPoolCreateInfo dpci;
    VkDescriptorSetAllocateInfo dsai;
    VkDescriptorImageInfo img_info;
    VkWriteDescriptorSet write;
    VkCommandPoolCreateInfo cpi;
    VkCommandBufferAllocateInfo cbai;
    VkFenceCreateInfo fci;
    VkDeviceSize vbuf_size;
    static const char *surface_candidates[] = {
        "VK_KHR_win32_surface", "VK_KHR_xlib_surface", "VK_KHR_wayland_surface",
        "VK_KHR_mirror_surface", "VK_KHR_display", "VK_KHR_android_surface"
    };

    if (!proc_addr || !make_surface || width < 1 || height < 1) return NULL;
    r = (CARender *)calloc(1, sizeof(CARender));
    if (!r) return NULL;
    r->fb_w = width;
    r->fb_h = height;
    r->desired_w = width;
    r->desired_h = height;

    r->get_inst_proc = (PFN_vkGetInstanceProcAddr)proc_addr("vkGetInstanceProcAddr", proc_user);
    if (!r->get_inst_proc) goto fail;
    g_vk.get_inst_proc = r->get_inst_proc;
    if (!load_all_instance_funcs(r)) goto fail;

    g_vk.enum_inst_ext(NULL, &inst_ext_count, NULL);
    if (inst_ext_count) {
        inst_exts = (VkExtensionProperties *)malloc(inst_ext_count * sizeof(VkExtensionProperties));
        if (inst_exts) g_vk.enum_inst_ext(NULL, &inst_ext_count, inst_exts);
    }
    if (!inst_exts || !ext_has(inst_exts, inst_ext_count, "VK_KHR_surface")) goto fail;
    enabled[enabled_count++] = "VK_KHR_surface";
    for (i = 0; i < (uint32_t)(sizeof(surface_candidates) / sizeof(surface_candidates[0])); i++) {
        if (ext_has(inst_exts, inst_ext_count, surface_candidates[i]))
            enabled[enabled_count++] = surface_candidates[i];
    }
    free(inst_exts);
    inst_exts = NULL;

    memset(&app, 0, sizeof(app));
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "Cube Arena";
    app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app.pEngineName = "CubeArenaVK";
    app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app.apiVersion = VK_API_VERSION_1_0;

    memset(&ici, 0, sizeof(ici));
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &app;
    ici.enabledExtensionCount = enabled_count;
    ici.ppEnabledExtensionNames = enabled;
    if (!VK_OK_OR_FALSE(g_vk.create_instance(&ici, NULL, &r->inst))) goto fail;

    r->surface = make_surface((void *)r->get_inst_proc, r->inst, window, surface_user);
    if (!r->surface) goto fail;

    g_vk.enum_phys(r->inst, &phys_count, NULL);
    if (phys_count == 0) goto fail;
    phys_list = (VkPhysicalDevice *)malloc(phys_count * sizeof(VkPhysicalDevice));
    if (!phys_list) goto fail;
    g_vk.enum_phys(r->inst, &phys_count, phys_list);

    for (i = 0; i < phys_count && picked < 0; i++) {
        uint32_t fam_count = 0, f;
        VkQueueFamilyProperties *fams;
        g_vk.get_qfam_props(phys_list[i], &fam_count, NULL);
        if (!fam_count) continue;
        fams = (VkQueueFamilyProperties *)malloc(fam_count * sizeof(VkQueueFamilyProperties));
        if (!fams) continue;
        g_vk.get_qfam_props(phys_list[i], &fam_count, fams);
        for (f = 0; f < fam_count; f++) {
            VkBool32 present = VK_FALSE;
            if (!(fams[f].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
            g_vk.get_surface_support(phys_list[i], f, r->surface, &present);
            if (present) { picked = (int)i; picked_family = f; break; }
        }
        free(fams);
    }
    if (picked < 0) goto fail;
    r->phys = phys_list[picked];
    r->queue_family = picked_family;
    free(phys_list);
    phys_list = NULL;

    g_vk.enum_dev_ext(r->phys, NULL, &dev_ext_count, NULL);
    if (dev_ext_count) {
        dev_exts = (VkExtensionProperties *)malloc(dev_ext_count * sizeof(VkExtensionProperties));
        if (dev_exts) g_vk.enum_dev_ext(r->phys, NULL, &dev_ext_count, dev_exts);
    }
    if (!dev_exts || !ext_has(dev_exts, dev_ext_count, "VK_KHR_swapchain")) goto fail;
    dev_enabled[dev_enabled_count++] = "VK_KHR_swapchain";
    if (ext_has(dev_exts, dev_ext_count, "VK_KHR_portability_subset"))
        dev_enabled[dev_enabled_count++] = "VK_KHR_portability_subset";
    free(dev_exts);
    dev_exts = NULL;

    memset(&qci, 0, sizeof(qci));
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = picked_family;
    qci.queueCount = 1;
    qci.pQueuePriorities = &(float){ 1.0f };
    memset(&dci, 0, sizeof(dci));
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = dev_enabled_count;
    dci.ppEnabledExtensionNames = dev_enabled;
    if (!VK_OK_OR_FALSE(g_vk.create_device(r->phys, &dci, NULL, &r->dev))) goto fail;
    if (!load_device_funcs(r)) goto fail;
    g_vk.get_device_queue(r->dev, picked_family, 0, &r->queue);

    /* Render pass needs the swapchain format: peek it first. */
    {
        uint32_t fmt_count = 0;
        VkSurfaceFormatKHR *fmts = NULL;
        r->color_format = VK_FORMAT_B8G8R8A8_UNORM;
        r->color_space = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        g_vk.get_surface_formats(r->phys, r->surface, &fmt_count, NULL);
        if (fmt_count) {
            fmts = (VkSurfaceFormatKHR *)malloc(fmt_count * sizeof(VkSurfaceFormatKHR));
            if (fmts) {
                uint32_t k;
                g_vk.get_surface_formats(r->phys, r->surface, &fmt_count, fmts);
                for (k = 0; k < fmt_count; k++) {
                    if (fmts[k].format == VK_FORMAT_B8G8R8A8_UNORM &&
                        fmts[k].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                        r->color_format = fmts[k].format;
                        r->color_space = fmts[k].colorSpace;
                        break;
                    }
                }
                free(fmts);
            }
        }
    }
    if (!make_render_pass(r)) goto fail;

    memset(&dslb, 0, sizeof(dslb));
    dslb.binding = 0;
    dslb.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    dslb.descriptorCount = 1;
    dslb.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    memset(&dsli, 0, sizeof(dsli));
    dsli.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dsli.bindingCount = 1;
    dsli.pBindings = &dslb;
    if (!VK_OK_OR_FALSE(g_vk.create_dsl(r->dev, &dsli, NULL, &r->dsl))) goto fail;

    if (!make_pipeline(r, arena_spirv_solid_frag, ARENA_SPIRV_SOLID_FRAG_WORDS, 0, &r->pipe_solid)) goto fail;
    if (!make_pipeline(r, arena_spirv_image_frag, ARENA_SPIRV_IMAGE_FRAG_WORDS, 1, &r->pipe_image)) goto fail;

    if (!make_hud_resources(r)) goto fail;

    memset(&pool_size, 0, sizeof(pool_size));
    pool_size.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    pool_size.descriptorCount = 1;
    memset(&dpci, 0, sizeof(dpci));
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.poolSizeCount = 1;
    dpci.pPoolSizes = &pool_size;
    dpci.maxSets = 1;
    if (!VK_OK_OR_FALSE(g_vk.create_descriptor_pool(r->dev, &dpci, NULL, &r->dpool))) goto fail;
    memset(&dsai, 0, sizeof(dsai));
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = r->dpool;
    dsai.descriptorSetCount = 1;
    dsai.pSetLayouts = &r->dsl;
    if (!VK_OK_OR_FALSE(g_vk.allocate_descriptor_sets(r->dev, &dsai, &r->dset))) goto fail;
    memset(&img_info, 0, sizeof(img_info));
    img_info.sampler = r->sampler;
    img_info.imageView = r->hud_view;
    img_info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    memset(&write, 0, sizeof(write));
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = r->dset;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &img_info;
    g_vk.update_descriptor_sets(r->dev, 1, &write, 0, NULL);

    vbuf_size = (VkDeviceSize)(CA_MAX_VERTS + 16) * (VkDeviceSize)sizeof(CAVertex);
    if (!make_buffer(r, vbuf_size,
                     VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                     &r->vbuf, &r->vmem, &r->vmap)) goto fail;

    memset(&cpi, 0, sizeof(cpi));
    cpi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpi.queueFamilyIndex = picked_family;
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    if (!VK_OK_OR_FALSE(g_vk.create_command_pool(r->dev, &cpi, NULL, &r->cmdpool))) goto fail;
    memset(&cbai, 0, sizeof(cbai));
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = r->cmdpool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 1;
    if (!VK_OK_OR_FALSE(g_vk.allocate_command_buffers(r->dev, &cbai, &r->cmd))) goto fail;

    memset(&fci, 0, sizeof(fci));
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    if (!VK_OK_OR_FALSE(g_vk.create_fence(r->dev, &fci, NULL, &r->fence))) goto fail;
    if (!make_semaphores(r)) goto fail;

    if (!make_swapchain(r)) goto fail;
    return r;

fail:
    free(inst_exts);
    free(dev_exts);
    free(phys_list);
    ca_vk_destroy(r);
    return NULL;
}

void ca_vk_resize(CARender *r, int width, int height) {
    if (!r) return;
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    if (width == r->desired_w && height == r->desired_h) return;
    r->desired_w = width;
    r->desired_h = height;
    r->need_recreate = 1;
}

int ca_vk_draw(CARender *r, const CAVertex *verts, int vert_count,
               const uint32_t *hud_pixels) {
    int attempt;
    if (!r || !r->dev || !r->swap) return -1;
    if (vert_count < 0 || vert_count > CA_MAX_VERTS) return -1;
    if (r->desired_w < 1 || r->desired_h < 1) return 0;

    for (attempt = 0; attempt < 2; attempt++) {
        uint32_t image_index = 0;
        VkResult res;
        VkCommandBufferBeginInfo bi;
        VkRenderPassBeginInfo rp;
        VkClearValue clear;
        VkViewport vp;
        VkRect2D scissor;
        float push[4];
        VkSubmitInfo submit;
        VkPresentInfoKHR present;
        CAVertex *dst;
        VkDeviceSize quad_offset;

        if (!VK_OK_OR_FALSE(g_vk.wait_for_fences(r->dev, 1, &r->fence, VK_TRUE, UINT64_MAX)))
            return -1;

        if (r->need_recreate) {
            destroy_swapchain_resources(r);
            if (!make_semaphores(r)) return -1;
            if (!make_swapchain(r)) return -1;
            r->need_recreate = 0;
        }

        res = g_vk.acquire_next_image(r->dev, r->swap, UINT64_MAX,
                                      r->image_ready, VK_NULL_HANDLE, &image_index);
        if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR) {
            if (attempt == 0) {
                destroy_swapchain_resources(r);
                if (!make_semaphores(r)) return -1;
                if (!make_swapchain(r)) return -1;
                continue;
            }
            return -1;
        }
        if (res != VK_SUCCESS) return -1;

        /* Upload scene vertices + fullscreen HUD quad into one buffer. */
        dst = (CAVertex *)r->vmap;
        if (vert_count > 0) memcpy(dst, verts, (size_t)vert_count * sizeof(CAVertex));
        {
            CAVertex *q = dst + vert_count;
            float w = (float)r->fb_w, h = (float)r->fb_h;
            q[0] = (CAVertex){ 0, 0, 0, 0, 255, 255, 255, 255 };
            q[1] = (CAVertex){ w, 0, 1, 0, 255, 255, 255, 255 };
            q[2] = (CAVertex){ w, h, 1, 1, 255, 255, 255, 255 };
            q[3] = (CAVertex){ 0, 0, 0, 0, 255, 255, 255, 255 };
            q[4] = (CAVertex){ w, h, 1, 1, 255, 255, 255, 255 };
            q[5] = (CAVertex){ 0, h, 0, 1, 255, 255, 255, 255 };
        }
        quad_offset = (VkDeviceSize)vert_count * (VkDeviceSize)sizeof(CAVertex);

        memset(&bi, 0, sizeof(bi));
        bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        g_vk.reset_command_buffer(r->cmd, 0);
        if (!VK_OK_OR_FALSE(g_vk.begin_command_buffer(r->cmd, &bi))) return -1;

        /* HUD texture upload through the staging buffer. */
        if (hud_pixels && r->hud_stage) {
            void *mapped = NULL;
            VkDeviceSize stage_size = (VkDeviceSize)r->fb_w * (VkDeviceSize)r->fb_h * 4u;
            VkImageMemoryBarrier bar;
            VkBufferImageCopy region;
            if (VK_OK_OR_FALSE(g_vk.map_memory(r->dev, r->hud_stage_mem, 0, stage_size, 0, &mapped))) {
                memcpy(mapped, hud_pixels, (size_t)stage_size);
                g_vk.unmap_memory(r->dev, r->hud_stage_mem);
            }
            memset(&bar, 0, sizeof(bar));
            bar.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            bar.srcAccessMask = r->hud_in_shader_layout ? VK_ACCESS_SHADER_READ_BIT : 0;
            bar.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            bar.oldLayout = r->hud_in_shader_layout ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                                                    : VK_IMAGE_LAYOUT_UNDEFINED;
            bar.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            bar.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            bar.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            bar.image = r->hud_img;
            bar.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            bar.subresourceRange.baseMipLevel = 0;
            bar.subresourceRange.levelCount = 1;
            bar.subresourceRange.baseArrayLayer = 0;
            bar.subresourceRange.layerCount = 1;
            g_vk.cmd_pipeline_barrier(r->cmd,
                r->hud_in_shader_layout ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &bar);
            memset(&region, 0, sizeof(region));
            region.bufferOffset = 0;
            region.bufferRowLength = 0;
            region.bufferImageHeight = 0;
            region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            region.imageSubresource.mipLevel = 0;
            region.imageSubresource.baseArrayLayer = 0;
            region.imageSubresource.layerCount = 1;
            region.imageOffset.x = 0;
            region.imageOffset.y = 0;
            region.imageOffset.z = 0;
            region.imageExtent.width = (uint32_t)r->fb_w;
            region.imageExtent.height = (uint32_t)r->fb_h;
            region.imageExtent.depth = 1;
            g_vk.cmd_copy_buffer_to_image(r->cmd, r->hud_stage, r->hud_img,
                                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
            bar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            bar.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            bar.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            bar.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            g_vk.cmd_pipeline_barrier(r->cmd,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                0, 0, NULL, 0, NULL, 1, &bar);
            r->hud_in_shader_layout = 1;
        }

        memset(&clear, 0, sizeof(clear));
        clear.color.float32[0] = 0.737f;
        clear.color.float32[1] = 0.827f;
        clear.color.float32[2] = 0.910f;
        clear.color.float32[3] = 1.0f;
        memset(&rp, 0, sizeof(rp));
        rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rp.renderPass = r->pass;
        rp.framebuffer = r->fbs[image_index];
        rp.renderArea.offset.x = 0;
        rp.renderArea.offset.y = 0;
        rp.renderArea.extent = r->extent;
        rp.clearValueCount = 1;
        rp.pClearValues = &clear;
        g_vk.cmd_begin_render_pass(r->cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);

        vp.x = 0.0f; vp.y = 0.0f;
        vp.width = (float)r->extent.width;
        vp.height = (float)r->extent.height;
        vp.minDepth = 0.0f; vp.maxDepth = 1.0f;
        /* viewport/scissor are dynamic state */
        g_vk.cmd_set_viewport(r->cmd, 0, 1, &vp);
        scissor.offset.x = 0;
        scissor.offset.y = 0;
        scissor.extent = r->extent;
        g_vk.cmd_set_scissor(r->cmd, 0, 1, &scissor);

        /* Pixel coords (origin top-left) -> NDC, same transform the
         * project's sprite.vert pipeline uses: {2/w, 2/h, -1, -1}
         * with a positive-height viewport (Vulkan NDC -1 is the top). */
        push[0] = 2.0f / (float)r->fb_w;
        push[1] = 2.0f / (float)r->fb_h;
        push[2] = -1.0f;
        push[3] = -1.0f;

        g_vk.cmd_bind_pipeline(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r->pipe_solid);
        g_vk.cmd_push_constants(r->cmd, r->layout_solid, VK_SHADER_STAGE_VERTEX_BIT,
                                0, sizeof(push), push);
        {
            VkDeviceSize off0 = 0;
            g_vk.cmd_bind_vertex_buffers(r->cmd, 0, 1, &r->vbuf, &off0);
        }
        if (vert_count > 0) g_vk.cmd_draw(r->cmd, (uint32_t)vert_count, 1, 0, 0);

        if (hud_pixels) {
            g_vk.cmd_bind_pipeline(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r->pipe_image);
            g_vk.cmd_push_constants(r->cmd, r->layout_image, VK_SHADER_STAGE_VERTEX_BIT,
                                    0, sizeof(push), push);
            g_vk.cmd_bind_descriptor_sets(r->cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                          r->layout_image, 0, 1, &r->dset, 0, NULL);
            g_vk.cmd_bind_vertex_buffers(r->cmd, 0, 1, &r->vbuf, &quad_offset);
            g_vk.cmd_draw(r->cmd, 6, 1, 0, 0);
        }

        g_vk.cmd_end_render_pass(r->cmd);
        if (!VK_OK_OR_FALSE(g_vk.end_command_buffer(r->cmd))) return -1;

        g_vk.reset_fences(r->dev, 1, &r->fence);
        memset(&submit, 0, sizeof(submit));
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &r->image_ready;
        {
            static const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            submit.pWaitDstStageMask = &wait_stage;
        }
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &r->cmd;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &r->render_done;
        if (!VK_OK_OR_FALSE(g_vk.queue_submit(r->queue, 1, &submit, r->fence))) return -1;

        memset(&present, 0, sizeof(present));
        present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &r->render_done;
        present.swapchainCount = 1;
        present.pSwapchains = &r->swap;
        present.pImageIndices = &image_index;
        res = g_vk.queue_present(r->queue, &present);
        if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR)
            r->need_recreate = 1;
        else if (res != VK_SUCCESS)
            return -1;
        return 0;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* Scene vertex builder (core GPU faces -> pixel-space triangles)     */
/* ------------------------------------------------------------------ */

static void chan3(uint32_t c, int *r, int *g, int *b) {
    *r = (int)((c >> 16) & 0xFFu);
    *g = (int)((c >> 8) & 0xFFu);
    *b = (int)(c & 0xFFu);
}
static uint32_t mix3(uint32_t c1, uint32_t c2, float t) {
    int r1, g1, b1, r2, g2, b2;
    chan3(c1, &r1, &g1, &b1);
    chan3(c2, &r2, &g2, &b2);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return ((uint32_t)(int)((float)r1 + ((float)r2 - (float)r1) * t) << 16) |
           ((uint32_t)(int)((float)g1 + ((float)g2 - (float)g1) * t) << 8) |
           (uint32_t)(int)((float)b1 + ((float)b2 - (float)b1) * t);
}

static void push_vert(CAVertex *out, int *count, int max_verts,
                      float x, float y, float u, float v,
                      int r, int g, int b, int a) {
    CAVertex *dst;
    if (*count >= max_verts) return;
    dst = &out[*count];
    dst->x = x; dst->y = y; dst->u = u; dst->v = v;
    dst->r = (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
    dst->g = (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
    dst->b = (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b));
    dst->a = (uint8_t)(a < 0 ? 0 : (a > 255 ? 255 : a));
    (*count)++;
}

static void push_quad(CAVertex *out, int *count, int max_verts,
                      float x0, float y0, float x1, float y1,
                      int r, int g, int b, int a) {
    push_vert(out, count, max_verts, x0, y0, 0, 0, r, g, b, a);
    push_vert(out, count, max_verts, x1, y0, 0, 0, r, g, b, a);
    push_vert(out, count, max_verts, x1, y1, 0, 0, r, g, b, a);
    push_vert(out, count, max_verts, x0, y0, 0, 0, r, g, b, a);
    push_vert(out, count, max_verts, x1, y1, 0, 0, r, g, b, a);
    push_vert(out, count, max_verts, x0, y1, 0, 0, r, g, b, a);
}

int ca_build_scene_verts(Arena *a, CAVertex *out, int max_verts) {
    int count = 0;
    int i, f;
    float horizon_y = 0.0f;
    uint32_t top = 0, horizon = 0;
    const ASceneFace *faces;
    int face_count = 0;
    float focal;

    if (!a || !out || max_verts < 64) return 0;
    arena_gpu_sky(a, &horizon_y, &top, &horizon);
    focal = arena_gpu_focal(a);

    /* Sky gradient bands (same colours as the software renderer). */
    {
        int band;
        float y_start = -(float)a->fh * 0.5f;
        float y_end = horizon_y + 2.0f;
        for (band = 0; band < 24; band++) {
            float t0 = (float)band / 24.0f;
            float t1 = (float)(band + 1) / 24.0f;
            float ya = y_start + (y_end - y_start) * t0;
            float yb = y_start + (y_end - y_start) * t1;
            float tm = (ya + yb) * 0.5f / (horizon_y > 1.0f ? horizon_y : 1.0f);
            uint32_t col = mix3(top, horizon, tm);
            int r, g, b;
            chan3(col, &r, &g, &b);
            push_quad(out, &count, max_verts,
                      -64.0f, ya, (float)a->fw + 64.0f, yb, r, g, b, 255);
            if (count >= max_verts) return count;
        }
    }

    /* Sun: soft outer disc + bright core, as triangle fans. */
    {
        float sx = 0, sy = 0, rad = 0;
        if (arena_gpu_sun(a, &sx, &sy, &rad)) {
            static const int segs = 20;
            int layer;
            for (layer = 0; layer < 2; layer++) {
                float rr = layer == 0 ? rad * 2.0f : rad;
                int alpha = layer == 0 ? 51 : 242;
                uint32_t col = layer == 0 ? 0xFFE9A8u : 0xFFDD77u;
                int r, g, b, s;
                chan3(col, &r, &g, &b);
                for (s = 0; s < segs; s++) {
                    float a0 = (float)s / (float)segs * 6.2831853f;
                    float a1 = (float)(s + 1) / (float)segs * 6.2831853f;
                    push_vert(out, &count, max_verts, sx, sy, 0, 0, r, g, b, alpha);
                    push_vert(out, &count, max_verts,
                              sx + cosf(a0) * rr, sy + sinf(a0) * rr, 0, 0, r, g, b, alpha);
                    push_vert(out, &count, max_verts,
                              sx + cosf(a1) * rr, sy + sinf(a1) * rr, 0, 0, r, g, b, alpha);
                }
            }
        }
    }

    /* World faces, already painter-sorted far -> near. */
    faces = arena_gpu_faces(a, &face_count);
    for (f = 0; f < face_count; f++) {
        const ASceneFace *fc = &faces[f];
        float px[ARENA_SCENE_MAXV], py[ARENA_SCENE_MAXV];
        int r, g, b, k;
        chan3(fc->col, &r, &g, &b);
        for (k = 0; k < fc->n; k++)
            arena_gpu_project(a, fc->v[k].x, fc->v[k].y, fc->v[k].z, &px[k], &py[k]);
        for (k = 1; k + 1 < fc->n; k++) {
            push_vert(out, &count, max_verts, px[0], py[0], 0, 0, r, g, b, 255);
            push_vert(out, &count, max_verts, px[k], py[k], 0, 0, r, g, b, 255);
            push_vert(out, &count, max_verts, px[k + 1], py[k + 1], 0, 0, r, g, b, 255);
            if (count >= max_verts) return count;
        }
    }

    /* Particles as camera-facing squares (same sizing as software path). */
    for (i = 0; i < ARENA_MAX_PARTS; i++) {
        const AParticle *p = &a->parts[i];
        float sx = 0, sy = 0, depth = 0, sz, lf;
        int r, g, b;
        if (p->life <= 0.0f) continue;
        if (!arena_gpu_world_to_screen(a, p->x, p->y, p->z, &sx, &sy, &depth)) continue;
        sz = focal * p->size / depth;
        if (sz < 1.0f) sz = 1.0f;
        if (sz > 10.0f) sz = 10.0f;
        lf = 0.35f + 0.65f * (p->maxlife > 0.0f ? p->life / p->maxlife : 0.0f);
        chan3(p->col, &r, &g, &b);
        push_quad(out, &count, max_verts,
                  sx - sz * 0.5f, sy - sz * 0.5f, sx + sz * 0.5f, sy + sz * 0.5f,
                  (int)((float)r * lf), (int)((float)g * lf), (int)((float)b * lf), 255);
        if (count >= max_verts) return count;
    }
    return count;
}
