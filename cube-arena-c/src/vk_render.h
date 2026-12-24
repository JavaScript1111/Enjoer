/*
 * Cube Arena - Vulkan renderer (Win32 platform).
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project. Vulkan is loaded dynamically
 * through a platform-provided proc-address callback, so no Vulkan SDK
 * or import library is needed at build time - only the vendor headers
 * in src/vk/ (Khronos, Apache-2.0 OR MIT) and a Vulkan driver at runtime.
 *
 * The scene is built by the core (arena_gpu_*): painter-sorted,
 * pre-shaded camera-space faces. This renderer triangulates them in
 * pixel space and rasterizes with the project's sprite.vert +
 * solid.frag / image.frag pipelines (see arena_shaders.h), then draws
 * the HUD as a textured quad from a straight-alpha overlay buffer.
 */
#ifndef CUBE_ARENA_VK_RENDER_H
#define CUBE_ARENA_VK_RENDER_H

#include <stdint.h>
#include "arena.h"
#include "vk/vulkan_core.h"

typedef struct {
    float x, y;   /* pixel coords, origin top-left */
    float u, v;
    uint8_t r, g, b, a;
} CAVertex;

#define CA_MAX_VERTS 32768

typedef void *(*CAProcAddrFn)(const char *name, void *user);
typedef VkSurfaceKHR (*CASurfaceFn)(void *get_instance_proc, VkInstance instance,
                                    void *window, void *user);

typedef struct CARender CARender;

/* Creates instance/device/swapchain/pipelines. width/height are the
 * arena framebuffer size (HUD texture). Returns NULL when Vulkan or a
 * suitable device/surface is unavailable. */
CARender *ca_vk_create(CAProcAddrFn proc_addr, void *proc_user,
                       CASurfaceFn make_surface, void *window, void *surface_user,
                       int width, int height);
void ca_vk_destroy(CARender *r);
void ca_vk_resize(CARender *r, int width, int height);

/* Draws scene triangles (pixel coords) + fullscreen HUD quad.
 * hud_pixels are our 0xAARRGGBB framebuffer layout (straight alpha).
 * Returns 0 on success, <0 on error. */
int ca_vk_draw(CARender *r, const CAVertex *verts, int vert_count,
               const uint32_t *hud_pixels);

/* Builds the scene vertex list from the arena GPU face list:
 * sky bands, sun discs, world faces, particles. Call after
 * arena_gpu_prepare(). Returns vertex count (capped at max_verts). */
int ca_build_scene_verts(Arena *a, CAVertex *out, int max_verts);

#endif /* CUBE_ARENA_VK_RENDER_H */
