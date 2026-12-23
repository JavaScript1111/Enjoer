/*
 * Cube Arena - Windows platform layer (Win32 + GDI software blit).
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project; system Win32 APIs only.
 * Build with build_win.sh (zig cc -target x86_64-windows-gnu).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include "arena.h"

#define CA_W 960
#define CA_H 540

static Arena g_arena;
static uint32_t g_fb[CA_W * CA_H];
static HWND g_hwnd;
static int g_win_w = CA_W, g_win_h = CA_H;
static int g_started = 0;          /* mouse captured, game running */
static int g_swallow_move = 0;
static float g_pending_dx = 0.0f, g_pending_dy = 0.0f;
static BITMAPINFO g_bi;

static void centre_cursor(void) {
    RECT rc;
    POINT pt;
    if (!GetClientRect(g_hwnd, &rc)) return;
    pt.x = (rc.right - rc.left) / 2;
    pt.y = (rc.bottom - rc.top) / 2;
    ClientToScreen(g_hwnd, &pt);
    SetCursorPos(pt.x, pt.y);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_SIZE:
        g_win_w = (int)LOWORD(lp);
        g_win_h = (int)HIWORD(lp);
        if (g_win_w < 1) g_win_w = 1;
        if (g_win_h < 1) g_win_h = 1;
        return 0;
    case WM_LBUTTONDOWN:
        if (!g_started) {
            g_started = 1;
            g_swallow_move = 1;
            SetCapture(hwnd);
            ShowCursor(FALSE);
            centre_cursor();
        }
        return 0;
    case WM_MOUSEMOVE:
        if (g_started) {
            RECT rc;
            POINT pt;
            if (g_swallow_move) {
                g_swallow_move = 0;
                centre_cursor();
                return 0;
            }
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            GetClientRect(hwnd, &rc);
            g_pending_dx += (float)(pt.x - (rc.right - rc.left) / 2);
            g_pending_dy += (float)(pt.y - (rc.bottom - rc.top) / 2);
            centre_cursor();
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE && g_started) {
            g_started = 0;
            ReleaseCapture();
            ShowCursor(TRUE);
        }
        return 0;
    default:
        return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

static void play_beep(int code) {
    /* freq Hz / duration ms per ASFX_* code; single short beeps only. */
    static const int freq[9] = { 0, 220, 110, 150, 880, 660, 440, 120, 80 };
    static const int dur[9]  = { 0, 60, 90, 110, 90, 140, 120, 220, 160 };
    if (code < 1 || code > 8) return;
    Beep((DWORD)freq[code], (DWORD)dur[code]);
}

static uint32_t poll_keys(void) {
    uint32_t keys = 0;
    if (GetAsyncKeyState('W')) keys |= AK_W;
    if (GetAsyncKeyState('S')) keys |= AK_S;
    if (GetAsyncKeyState('A')) keys |= AK_A;
    if (GetAsyncKeyState('D')) keys |= AK_D;
    if (GetAsyncKeyState(VK_UP)) keys |= AK_UP;
    if (GetAsyncKeyState(VK_DOWN)) keys |= AK_DOWN;
    if (GetAsyncKeyState(VK_LEFT)) keys |= AK_LEFT;
    if (GetAsyncKeyState(VK_RIGHT)) keys |= AK_RIGHT;
    if (GetAsyncKeyState(VK_SPACE)) keys |= AK_SPACE;
    if (GetAsyncKeyState(VK_SHIFT)) keys |= AK_SHIFT;
    if (GetAsyncKeyState('P')) keys |= AK_P;
    if (GetAsyncKeyState('R')) keys |= AK_R;
    if (GetAsyncKeyState('H')) keys |= AK_H;
    if (GetAsyncKeyState(VK_ESCAPE)) keys |= AK_ESC;
    if (GetAsyncKeyState(VK_RETURN)) keys |= AK_ENTER;
    if (g_started && GetAsyncKeyState(VK_LBUTTON)) keys |= AK_MOUSEATK;
    return keys;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSA wc;
    MSG msg;
    LARGE_INTEGER freq, t0, t1;
    double acc = 0.0;
    (void)prev; (void)cmd;

    memset(&g_arena, 0, sizeof(g_arena));
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.lpszClassName = "CubeArenaDemo";
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    if (!RegisterClassA(&wc)) return 1;

    g_hwnd = CreateWindowA(wc.lpszClassName, "Cube Arena",
                           WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           CA_W + 16, CA_H + 39, NULL, NULL, inst, NULL);
    if (!g_hwnd) return 1;
    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    memset(&g_bi, 0, sizeof(g_bi));
    g_bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    g_bi.bmiHeader.biWidth = CA_W;
    g_bi.bmiHeader.biHeight = -CA_H; /* top-down rows */
    g_bi.bmiHeader.biPlanes = 1;
    g_bi.bmiHeader.biBitCount = 32;
    g_bi.bmiHeader.biCompression = BI_RGB;

    arena_init(&g_arena, g_fb, CA_W, CA_H);
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    for (;;) {
        double dt;
        int code;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return (int)msg.wParam;
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        QueryPerformanceCounter(&t1);
        dt = (double)(t1.QuadPart - t0.QuadPart) / (double)freq.QuadPart;
        t0 = t1;
        if (dt > 0.05) dt = 0.05;
        if (dt < 0.0) dt = 0.0;
        acc += dt;

        if (g_started) {
            /* Fixed-step simulation for stable behaviour at any refresh. */
            while (acc >= 1.0 / 120.0) {
                arena_frame(&g_arena, 1.0f / 120.0f, poll_keys(),
                            g_pending_dx, g_pending_dy);
                g_pending_dx = 0.0f;
                g_pending_dy = 0.0f;
                acc -= 1.0 / 120.0;
            }
            while ((code = arena_sfx_take(&g_arena)) != 0) play_beep(code);
        } else {
            acc = 0.0;
            g_pending_dx = 0.0f;
            g_pending_dy = 0.0f;
        }
        arena_render(&g_arena);

        {
            HDC dc = GetDC(g_hwnd);
            if (dc) {
                StretchDIBits(dc, 0, 0, g_win_w, g_win_h,
                              0, 0, CA_W, CA_H, g_fb, &g_bi,
                              DIB_RGB_COLORS, SRCCOPY);
                if (!g_started) {
                    RECT rc;
                    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
                    HGDIOBJ old = font ? SelectObject(dc, font) : NULL;
                    SetBkMode(dc, TRANSPARENT);
                    SetTextColor(dc, RGB(255, 255, 255));
                    GetClientRect(g_hwnd, &rc);
                    DrawTextA(dc, "CLICK TO PLAY  -  WASD MOVE, MOUSE LOOK, SPACE/CLICK HIT",
                              -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    if (old) SelectObject(dc, old);
                }
                ReleaseDC(g_hwnd, dc);
            }
        }
        if (dt < 0.001) Sleep(1);
    }
}
