/*
 * Mini Craft - Vulkan renderer (Win32 platform).
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project (adapted from the Cube Arena
 * demo's renderer). Vulkan is loaded dynamically through a
 * platform-provided proc-address callback, so no Vulkan SDK or import
 * library is needed at build time - only the vendor headers in src/vk/
 * (Khronos, Apache-2.0 OR MIT) and a Vulkan driver at runtime.
 *
 * The scene arrives as pixel-space triangles drawn with the project's
 * sprite.vert + solid.frag / image.frag pipelines (see ca_shaders.h);
 * the HUD is drawn as a textured quad from a straight-alpha buffer.
 */
#ifndef MINI_CRAFT_VK_RENDER_H
#define MINI_CRAFT_VK_RENDER_H

#include <stdint.h>
#include "vk/vulkan_core.h"

typedef struct {
    float x, y;   /* pixel coords, origin top-left */
    float u, v;
    uint8_t r, g, b, a;
} CAVertex;

#define CA_MAX_VERTS 262144

typedef void *(*CAProcAddrFn)(const char *name, void *user);
typedef VkSurfaceKHR (*CASurfaceFn)(void *get_instance_proc, VkInstance instance,
                                    void *window, void *user);

typedef struct CARender CARender;

/* Creates instance/device/swapchain/pipelines. width/height are the
 * HUD texture size. Returns NULL when Vulkan or a suitable
 * device/surface is unavailable. */
CARender *ca_vk_create(CAProcAddrFn proc_addr, void *proc_user,
                       CASurfaceFn make_surface, void *window, void *surface_user,
                       int width, int height);
void ca_vk_destroy(CARender *r);
void ca_vk_resize(CARender *r, int width, int height);

/* Draws scene triangles (pixel coords) + fullscreen HUD quad.
 * hud_pixels are 0xAARRGGBB (straight alpha). Returns 0 on success. */
int ca_vk_draw(CARender *r, const CAVertex *verts, int vert_count,
               const uint32_t *hud_pixels);

#endif /* MINI_CRAFT_VK_RENDER_H */
