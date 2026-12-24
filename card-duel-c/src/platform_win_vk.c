/*
 * Card Duel - Win32 platform, Vulkan only.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project. The native window handle goes
 * straight into vkCreateWin32SurfaceKHR (native window -> surface ->
 * swapchain); no SDL,
 * no software fallback. Vulkan is loaded dynamically (vulkan-1.dll)
 * and shaders are embedded SPIR-V (see duel_shaders.h), so no Vulkan SDK
 * or import library is needed at build time.
 *
 * The duel core renders into a CPU framebuffer; the Vulkan renderer
 * presents it as a fullscreen textured quad (image.frag pipeline).
 */
#undef UNICODE
#undef _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h> /* GET_X_LPARAM */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "duel.h"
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

static HWND g_hwnd = NULL;
static Duel *g_duel = NULL;
static int g_fb_w = 1280, g_fb_h = 720;

static void client_to_fb(LPARAM lp, int *fx, int *fy) {
    RECT cr;
    int cw, ch;
    GetClientRect(g_hwnd, &cr);
    cw = cr.right - cr.left;
    ch = cr.bottom - cr.top;
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    *fx = GET_X_LPARAM(lp) * g_fb_w / cw;
    *fy = GET_Y_LPARAM(lp) * g_fb_h / ch;
}

int WINAPI WinMain(HINSTANCE hinst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc;
    HWND hwnd;
    Duel duel;
    CARender *vk = NULL;
    HMODULE dll = NULL;
    static uint32_t fb_pixels[1280 * 720];
    double acc = 0.0;
    DWORD last_tick;

    (void)prev; (void)cmd; (void)show;

    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hinst;
    wc.lpszClassName = L"CardDuelVK";
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)(uintptr_t)32512); /* IDC_ARROW */
    if (!RegisterClassW(&wc)) return 1;
    hwnd = CreateWindowExW(0, L"CardDuelVK", L"Карточная Дуэль - Vulkan",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           1300, 760, NULL, NULL, hinst, NULL);
    if (!hwnd) return 1;
    g_hwnd = hwnd;
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    memset(&duel, 0, sizeof(duel));
    duel_init(&duel, fb_pixels, g_fb_w, g_fb_h);
    g_duel = &duel;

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
                                  NULL, g_fb_w, g_fb_h);
            }
        }
    }
    if (!vk) {
        MessageBoxW(hwnd,
                    L"Vulkan не найден или не удалось создать устройство.\n"
                    L"Нужен установленный драйвер Vulkan (vulkan-1.dll).",
                    L"Карточная Дуэль - Vulkan", MB_OK | MB_ICONERROR);
        if (dll) FreeLibrary(dll);
        return 1;
    }

    last_tick = GetTickCount();
    for (;;) {
        MSG msg;
        DWORD now, elapsed_ms;
        int steps, s;

        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            if (msg.message == WM_LBUTTONDOWN) {
                int fx, fy;
                client_to_fb(msg.lParam, &fx, &fy);
                duel_mouse_down(&duel, fx, fy);
            } else if (msg.message == WM_MOUSEMOVE) {
                int fx, fy;
                client_to_fb(msg.lParam, &fx, &fy);
                duel_mouse_move(&duel, fx, fy);
            } else if (msg.message == WM_KEYDOWN) {
                if (msg.wParam >= '1' && msg.wParam <= '8')
                    duel_key_num(&duel, (int)(msg.wParam - '1'));
                else if (msg.wParam == 'E')
                    duel_key_end_turn(&duel);
                else if (msg.wParam == VK_RETURN)
                    duel_key_confirm(&duel);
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
        for (s = 0; s < steps; s++)
            duel_frame(&duel, 1.0f / 60.0f);

        duel_render(&duel);
        if (ca_vk_draw(vk, NULL, 0, fb_pixels) < 0) {
            MessageBoxW(hwnd,
                        L"Ошибка Vulkan при отрисовке кадра.",
                        L"Карточная Дуэль - Vulkan", MB_OK | MB_ICONERROR);
            goto done;
        }

    }

done:
    if (vk) ca_vk_destroy(vk);
    if (dll) FreeLibrary(dll);
    return 0;
}
