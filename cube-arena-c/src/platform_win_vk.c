/*
 * Cube Arena - Win32 platform, Vulkan only.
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
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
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
static int g_mouse_button = 0;

static void beep_tone(int freq, int ms) {
    Beep((DWORD)(freq > 20 ? freq : 20), (DWORD)(ms > 1 ? ms : 1));
}

int WINAPI WinMain(HINSTANCE hinst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc;
    HWND hwnd;
    Arena arena;
    CARender *vk = NULL;
    HMODULE dll = NULL;
    static uint32_t fb_pixels[1600 * 900]; /* arena's own buffer (overlay target swaps it) */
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
    wc.lpszClassName = L"CubeArenaVK";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)(uintptr_t)32512); /* IDC_ARROW */
    if (!RegisterClassW(&wc)) return 1;
    hwnd = CreateWindowExW(0, L"CubeArenaVK", L"Cube Arena - Vulkan",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           1280, 760, NULL, NULL, hinst, NULL);
    if (!hwnd) return 1;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    memset(&arena, 0, sizeof(arena));
    arena_init(&arena, fb_pixels, fb_w, fb_h);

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
                    L"Cube Arena - Vulkan", MB_OK | MB_ICONERROR);
        if (dll) FreeLibrary(dll);
        return 1;
    }

    last_tick = GetTickCount();
    for (;;) {
        MSG msg;
        DWORD now, elapsed_ms;
        int steps, s, ev;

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
                g_mouse_button = 1;
                if (!g_capture) { SetCapture(hwnd); g_capture = 1; }
            } else if (msg.message == WM_LBUTTONUP) {
                g_mouse_button = 0;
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
            if (g_keys['W']) keys |= AK_W;
            if (g_keys['S']) keys |= AK_S;
            if (g_keys['A']) keys |= AK_A;
            if (g_keys['D']) keys |= AK_D;
            if (g_keys[VK_UP]) keys |= AK_UP;
            if (g_keys[VK_DOWN]) keys |= AK_DOWN;
            if (g_keys[VK_LEFT]) keys |= AK_LEFT;
            if (g_keys[VK_RIGHT]) keys |= AK_RIGHT;
            if (g_keys[VK_SPACE]) keys |= AK_SPACE;
            if (g_keys[VK_SHIFT]) keys |= AK_SHIFT;
            if (g_keys['P']) keys |= AK_P;
            if (g_keys['R']) keys |= AK_R;
            if (g_keys['H']) keys |= AK_H;
            if (g_keys[VK_ESCAPE]) keys |= AK_ESC;
            if (g_keys[VK_RETURN]) keys |= AK_ENTER;
            if (g_mouse_button) keys |= AK_MOUSEATK;

            /* Clamp wild deltas (warp glitches, focus jumps). */
            if (g_pending_dx > 300) g_pending_dx = 300;
            if (g_pending_dx < -300) g_pending_dx = -300;
            if (g_pending_dy > 300) g_pending_dy = 300;
            if (g_pending_dy < -300) g_pending_dy = -300;
            mdx = (float)g_pending_dx * 0.0022f;
            mdy = (float)g_pending_dy * 0.0022f;
            for (s = 0; s < steps; s++) {
                arena_frame(&arena, 1.0f / 60.0f, keys, mdx, mdy);
                /* Mouse deltas apply once, then are consumed. */
                mdx = 0.0f;
                mdy = 0.0f;
            }
            g_pending_dx = 0;
            g_pending_dy = 0;
        }

        {
            int nv;
            arena_gpu_prepare(&arena);
            nv = ca_build_scene_verts(&arena, verts, CA_MAX_VERTS);
            arena_render_overlay(&arena, hud_pixels);
            if (ca_vk_draw(vk, verts, nv, hud_pixels) < 0) {
                MessageBoxW(hwnd,
                            L"Ошибка Vulkan при отрисовке кадра.",
                            L"Cube Arena - Vulkan", MB_OK | MB_ICONERROR);
                goto done;
            }
        }

        ev = arena_sfx_take(&arena);
        while (ev) {
            int bit = ev & -ev;
            if (bit == (1 << ASFX_SWING)) beep_tone(220, 40);
            else if (bit == (1 << ASFX_HIT)) beep_tone(140, 60);
            else if (bit == (1 << ASFX_HURT)) beep_tone(110, 80);
            else if (bit == (1 << ASFX_PICKUP)) beep_tone(880, 70);
            else if (bit == (1 << ASFX_DEATH)) beep_tone(70, 150);
            else if (bit == (1 << ASFX_KILL)) { beep_tone(330, 60); beep_tone(520, 80); }
            else if (bit == (1 << ASFX_WAVE_CLEAR)) beep_tone(440, 120);
            else if (bit == (1 << ASFX_WAVE_START)) beep_tone(520, 100);
            ev &= ev - 1;
        }
    }

done:
    if (vk) ca_vk_destroy(vk);
    if (dll) FreeLibrary(dll);
    return 0;
}
