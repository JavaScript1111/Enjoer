/*
 * Mini Craft - Win32 platform, Vulkan only.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project. The native window handle goes
 * straight into vkCreateWin32SurfaceKHR (same scheme as the project's
 * Vulkan backend: native window -> surface -> swapchain); no SDL, no
 * software fallback. Vulkan is loaded dynamically (vulkan-1.dll) and
 * shaders are embedded SPIR-V (see ca_shaders.h), so no Vulkan SDK or
 * import library is needed at build time.
 */
#undef UNICODE
#undef _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h> /* GET_X_LPARAM */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "craft.h"
#include "vk_render.h"

/* vkCreateWin32SurfaceKHR types (not in vulkan_core.h). */
typedef struct VkWin32SurfaceCreateInfoKHR {
    VkStructureType sType;
    const void *pNext;
    uint32_t flags;
    HINSTANCE hinstance;
    HWND hwnd;
} VkWin32SurfaceCreateInfoKHR;
typedef VkResult (WINAPI *CAWinSurfaceFn)(VkInstance, const VkWin32SurfaceCreateInfoKHR *,
                                          const VkAllocationCallbacks *, VkSurfaceKHR *);

static VkSurfaceKHR win_surface(void *get_instance_proc, VkInstance instance,
                                void *window, void *user) {
    CAWinSurfaceFn create = (CAWinSurfaceFn)get_instance_proc;
    VkWin32SurfaceCreateInfoKHR ci;
    VkSurfaceKHR surf = VK_NULL_HANDLE;
    (void)user;
    if (!create) return VK_NULL_HANDLE;
    memset(&ci, 0, sizeof(ci));
    ci.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    ci.hwnd = (HWND)window;
    ci.hinstance = (HINSTANCE)GetModuleHandleW(NULL);
    if (create(instance, &ci, NULL, &surf) != VK_SUCCESS) return VK_NULL_HANDLE;
    return surf;
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (msg == WM_ERASEBKGND) return 1; /* Vulkan presents every pixel */
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static CAWinSurfaceFn g_surface_fn = NULL;

static VkSurfaceKHR win_surface_wrap(void *get_instance_proc, VkInstance instance,
                                     void *window, void *user) {
    (void)get_instance_proc; (void)user;
    return win_surface((void *)g_surface_fn, instance, window, user);
}

static void *win_vk_proc_addr(const char *name, void *user) {
    HMODULE dll = (HMODULE)user;
    return (void *)GetProcAddress(dll, name);
}

static int g_keys[256];
static int g_capture = 0;
static int g_pending_dx = 0, g_pending_dy = 0;
static int g_mouse_l = 0, g_mouse_r = 0;

static void beep_tone(int freq, int ms) {
    Beep((DWORD)(freq > 20 ? freq : 20), (DWORD)(ms > 1 ? ms : 1));
}

/* ------------------------------------------------------------------ */
/* Scene vertex builder: core GPU faces -> pixel-space triangles      */
/* ------------------------------------------------------------------ */

static void push_vert(CAVertex *out, int *count, int max_verts,
                      float x, float y, int r, int g, int b, int a,
                      float u, float v) {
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

static void push_quad_px(CAVertex *out, int *count, int max_verts,
                         float x0, float y0, float x1, float y1,
                         int r, int g, int b, int a) {
    push_vert(out, count, max_verts, x0, y0, r, g, b, a, 0, 0);
    push_vert(out, count, max_verts, x1, y0, r, g, b, a, 0, 0);
    push_vert(out, count, max_verts, x1, y1, r, g, b, a, 0, 0);
    push_vert(out, count, max_verts, x0, y0, r, g, b, a, 0, 0);
    push_vert(out, count, max_verts, x1, y1, r, g, b, a, 0, 0);
    push_vert(out, count, max_verts, x0, y1, r, g, b, a, 0, 0);
}

static uint32_t mix3(uint32_t c1, uint32_t c2, float t) {
    int r1 = (int)((c1 >> 16) & 0xFFu), g1 = (int)((c1 >> 8) & 0xFFu), b1 = (int)(c1 & 0xFFu);
    int r2 = (int)((c2 >> 16) & 0xFFu), g2 = (int)((c2 >> 8) & 0xFFu), b2 = (int)(c2 & 0xFFu);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return ((uint32_t)(int)((float)r1 + ((float)r2 - (float)r1) * t) << 16) |
           ((uint32_t)(int)((float)g1 + ((float)g2 - (float)g1) * t) << 8) |
           (uint32_t)(int)((float)b1 + ((float)b2 - (float)b1) * t);
}

static int build_scene_verts(Craft *c, CAVertex *out, int max_verts) {
    int count = 0;
    int f, band;
    float horizon_y = 0.0f;
    uint32_t top = 0, horizon = 0;
    const CSceneFace *faces;
    int face_count = 0;
    float focal;

    craft_gpu_sky(c, &horizon_y, &top, &horizon);
    focal = craft_gpu_focal(c);
    (void)focal;

    /* Sky gradient bands. */
    {
        float y_start = -(float)c->fh * 0.5f;
        float y_end = horizon_y + 2.0f;
        for (band = 0; band < 24; band++) {
            float t0 = (float)band / 24.0f;
            float t1 = (float)(band + 1) / 24.0f;
            float ya = y_start + (y_end - y_start) * t0;
            float yb = y_start + (y_end - y_start) * t1;
            float tm = (ya + yb) * 0.5f / (horizon_y > 1.0f ? horizon_y : 1.0f);
            uint32_t col = mix3(top, horizon, tm);
            push_quad_px(out, &count, max_verts,
                         -64.0f, ya, (float)c->fw + 64.0f, yb,
                         (int)((col >> 16) & 0xFFu), (int)((col >> 8) & 0xFFu),
                         (int)(col & 0xFFu), 255);
            if (count >= max_verts) return count;
        }
    }

    /* World faces, painter-sorted far -> near by the core. */
    faces = craft_gpu_faces(c, &face_count);
    for (f = 0; f < face_count; f++) {
        const CSceneFace *fc = &faces[f];
        float px[6], py[6];
        int r = (int)((fc->col >> 16) & 0xFFu);
        int g = (int)((fc->col >> 8) & 0xFFu);
        int b = (int)(fc->col & 0xFFu);
        int k;
        for (k = 0; k < fc->n; k++)
            craft_gpu_project(c, fc->v[k].x, fc->v[k].y, fc->v[k].z, &px[k], &py[k]);
        for (k = 1; k + 1 < fc->n; k++) {
            push_vert(out, &count, max_verts, px[0], py[0], r, g, b, 255, 0, 0);
            push_vert(out, &count, max_verts, px[k], py[k], r, g, b, 255, 0, 0);
            push_vert(out, &count, max_verts, px[k + 1], py[k + 1], r, g, b, 255, 0, 0);
            if (count >= max_verts) return count;
        }
    }

    /* Target block highlight: slightly inflated translucent white box. */
    {
        int tx, ty, tz;
        if (craft_gpu_target(c, &tx, &ty, &tz)) {
            float sy = sinf(c->yaw), cy = cosf(c->yaw);
            float sp = sinf(c->pitch), cp = cosf(c->pitch);
            float fwd[3] = {-sy * cp, sp, -cy * cp};
            float right[3] = {cy, 0.0f, -sy};
            float up[3];
            float eye[3] = {c->px, c->py + 1.62f, c->pz};
            float cxw = (float)tx + 0.5f, cyw = (float)ty + 0.5f, czw = (float)tz + 0.5f;
            float s = 0.515f;
            int d, k;
            static const int corner[6][4][3] = {
                {{1,0,1},{1,0,0},{1,1,0},{1,1,1}},
                {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
                {{0,1,1},{1,1,1},{1,1,0},{0,1,0}},
                {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
                {{1,0,1},{0,0,1},{0,1,1},{1,1,1}},
                {{0,0,0},{1,0,0},{1,1,0},{0,1,0}}
            };
            up[0] = right[1] * fwd[2] - right[2] * fwd[1];
            up[1] = right[2] * fwd[0] - right[0] * fwd[2];
            up[2] = right[0] * fwd[1] - right[1] * fwd[0];
            for (d = 0; d < 6; d++) {
                float px[4], py[4];
                int behind = 0;
                for (k = 0; k < 4; k++) {
                    float wx = cxw + ((float)corner[d][k][0] - 0.5f) * 2.0f * s;
                    float wy = cyw + ((float)corner[d][k][1] - 0.5f) * 2.0f * s;
                    float wz = czw + ((float)corner[d][k][2] - 0.5f) * 2.0f * s;
                    float dx = wx - eye[0], dy = wy - eye[1], dz = wz - eye[2];
                    float camx = dx * right[0] + dy * right[1] + dz * right[2];
                    float camy = dx * up[0] + dy * up[1] + dz * up[2];
                    float camz = dx * fwd[0] + dy * fwd[1] + dz * fwd[2];
                    if (camz < 0.25f) { behind = 1; break; }
                    craft_gpu_project(c, camx, camy, camz, &px[k], &py[k]);
                }
                if (behind) continue;
                push_vert(out, &count, max_verts, px[0], py[0], 255, 255, 255, 80, 0, 0);
                push_vert(out, &count, max_verts, px[1], py[1], 255, 255, 255, 80, 0, 0);
                push_vert(out, &count, max_verts, px[2], py[2], 255, 255, 255, 80, 0, 0);
                push_vert(out, &count, max_verts, px[0], py[0], 255, 255, 255, 80, 0, 0);
                push_vert(out, &count, max_verts, px[2], py[2], 255, 255, 255, 80, 0, 0);
                push_vert(out, &count, max_verts, px[3], py[3], 255, 255, 255, 80, 0, 0);
                if (count >= max_verts) return count;
            }
        }
    }
    return count;
}

/* ------------------------------------------------------------------ */

int WINAPI WinMain(HINSTANCE hinst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc;
    HWND hwnd;
    Craft craft;
    CARender *vk = NULL;
    HMODULE dll = NULL;
    static uint32_t fb_pixels[1600 * 900];
    static uint32_t hud_pixels[1600 * 900];
    static CAVertex verts[CA_MAX_VERTS];
    int fb_w = 1280, fb_h = 720;
    double acc = 0.0;
    DWORD last_tick;

    (void)prev; (void)cmd; (void)show;

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hinst;
    wc.lpszClassName = L"MiniCraftVK";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)(uintptr_t)32512); /* IDC_ARROW */
    if (!RegisterClassW(&wc)) return 1;
    hwnd = CreateWindowExW(0, L"MiniCraftVK", L"Mini Craft - Vulkan",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           1280, 760, NULL, NULL, hinst, NULL);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    memset(&craft, 0, sizeof(craft));
    craft_init(&craft, fb_pixels, fb_w, fb_h);

    /* Vulkan only: load the loader, create the surface from our own
     * window handle and bring the renderer up. Any failure is fatal
     * (message box), there is deliberately no software fallback. */
    dll = LoadLibraryW(L"vulkan-1.dll");
    if (dll) {
        PFN_vkGetInstanceProcAddr get_ip =
            (PFN_vkGetInstanceProcAddr)(void *)GetProcAddress(dll, "vkGetInstanceProcAddr");
        if (get_ip) {
            g_surface_fn = (CAWinSurfaceFn)(void *)get_ip(NULL, "vkCreateWin32SurfaceKHR");
            if (g_surface_fn) {
                vk = ca_vk_create(win_vk_proc_addr, dll, win_surface_wrap, hwnd,
                                  NULL, fb_w, fb_h);
            }
        }
    }
    if (!vk) {
        MessageBoxW(hwnd,
                    L"Vulkan не найден или не удалось создать устройство.\n"
                    L"Нужен установленный драйвер Vulkan (vulkan-1.dll).",
                    L"Mini Craft - Vulkan", MB_OK | MB_ICONERROR);
        if (dll) FreeLibrary(dll);
        return 1;
    }

    last_tick = GetTickCount();
    for (;;) {
        MSG msg;
        DWORD now, elapsed_ms;
        int steps, s, act;

        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            if (msg.message == WM_KEYDOWN) {
                if (msg.wParam < 256) g_keys[msg.wParam] = 1;
                if (msg.wParam == VK_ESCAPE && g_capture) {
                    ReleaseCapture();
                    g_capture = 0;
                }
            } else if (msg.message == WM_KEYUP) {
                if (msg.wParam < 256) g_keys[msg.wParam] = 0;
            } else if (msg.message == WM_LBUTTONDOWN) {
                g_mouse_l = 1;
                if (!g_capture) { SetCapture(hwnd); g_capture = 1; }
            } else if (msg.message == WM_LBUTTONUP) {
                g_mouse_l = 0;
            } else if (msg.message == WM_RBUTTONDOWN) {
                g_mouse_r = 1;
                if (!g_capture) { SetCapture(hwnd); g_capture = 1; }
            } else if (msg.message == WM_RBUTTONUP) {
                g_mouse_r = 0;
            } else if (msg.message == WM_MOUSEMOVE) {
                if (g_capture) {
                    /* Client-area center (lParam is in client coords);
                     * warp back through ClientToScreen so deltas stay
                     * relative to the window, not the screen origin. */
                    RECT cr;
                    POINT center;
                    GetClientRect(hwnd, &cr);
                    center.x = (cr.right - cr.left) / 2;
                    center.y = (cr.bottom - cr.top) / 2;
                    g_pending_dx += GET_X_LPARAM(msg.lParam) - center.x;
                    g_pending_dy += GET_Y_LPARAM(msg.lParam) - center.y;
                    ClientToScreen(hwnd, &center);
                    SetCursorPos(center.x, center.y);
                }
            } else if (msg.message == WM_SIZE) {
                ca_vk_resize(vk, (int)LOWORD(msg.lParam), (int)HIWORD(msg.lParam));
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        now = GetTickCount();
        elapsed_ms = now - last_tick;
        last_tick = now;
        if (elapsed_ms > 100) elapsed_ms = 100;
        if (elapsed_ms == 0) elapsed_ms = 1;
        acc += (double)elapsed_ms / 1000.0;
        steps = (int)(acc / (1.0 / 60.0));
        if (steps > 5) steps = 5;
        acc -= (double)steps * (1.0 / 60.0);
        if (acc > 0.25) acc = 0.25;

        {
            uint32_t keys = 0;
            float mdx, mdy;
            if (g_keys['W']) keys |= CK_W;
            if (g_keys['S']) keys |= CK_S;
            if (g_keys['A']) keys |= CK_A;
            if (g_keys['D']) keys |= CK_D;
            if (g_keys[VK_UP]) keys |= CK_W;
            if (g_keys[VK_DOWN]) keys |= CK_S;
            if (g_keys[VK_LEFT]) keys |= CK_A;
            if (g_keys[VK_RIGHT]) keys |= CK_D;
            if (g_keys[VK_SPACE]) keys |= CK_SPACE;
            if (g_keys[VK_SHIFT]) keys |= CK_SHIFT;
            if (g_keys['1']) keys |= CK_1;
            if (g_keys['2']) keys |= CK_2;
            if (g_keys['3']) keys |= CK_3;
            if (g_keys['4']) keys |= CK_4;
            if (g_keys['5']) keys |= CK_5;
            if (g_keys['6']) keys |= CK_6;
            if (g_mouse_l) keys |= CK_BREAK;
            if (g_mouse_r) keys |= CK_PLACE;

            if (g_pending_dx > 300) g_pending_dx = 300;
            if (g_pending_dx < -300) g_pending_dx = -300;
            if (g_pending_dy > 300) g_pending_dy = 300;
            if (g_pending_dy < -300) g_pending_dy = -300;
            mdx = (float)g_pending_dx * 0.0022f;
            mdy = (float)g_pending_dy * 0.0022f;
            for (s = 0; s < steps; s++) {
                craft_frame(&craft, 1.0f / 60.0f, keys, mdx, mdy);
                mdx = 0.0f;
                mdy = 0.0f;
            }
            g_pending_dx = 0;
            g_pending_dy = 0;
        }

        {
            int nv;
            craft_gpu_prepare(&craft);
            nv = build_scene_verts(&craft, verts, CA_MAX_VERTS);
            craft_render_overlay(&craft, hud_pixels);
            if (ca_vk_draw(vk, verts, nv, hud_pixels) < 0) {
                MessageBoxW(hwnd,
                            L"Ошибка Vulkan при отрисовке кадра.",
                            L"Mini Craft - Vulkan", MB_OK | MB_ICONERROR);
                goto done;
            }
        }

        act = craft_take_action(&craft);
        if (act == CBACT_BREAK) beep_tone(180, 45);
        else if (act == CBACT_PLACE) beep_tone(330, 45);
    }

done:
    if (vk) ca_vk_destroy(vk);
    if (dll) FreeLibrary(dll);
    return 0;
}
