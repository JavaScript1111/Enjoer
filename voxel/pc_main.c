/* pc_main.c - Cubic Battle 4: Voxel - PC platform layer.
 *
 * Windows: real window (Win32), 640x360 render blit upscaled, WASD/mouse,
 * miniaudio MP3/WAV playback (loose assets folder next to the exe).
 * Other hosts (CI / this Linux sandbox): --headless prefix frames mode that
 * renders scripted frames and dumps PPM screenshots - used to verify the game
 * without a display or sound card.
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "voxel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Embedded asset payload reader (same format CB4's EXE carries). Lets a bare
 * CubicBattle4Voxel.exe run without an assets folder: on first launch the
 * payload is extracted to a temp cache and used from there. */
#include "platform/pc/pc_embedded.inc"

void voxelAudioInit(const char *assetBase);
void voxelAudioPump(void);
void voxelAudioShutdown(void);

/* ---------------- asset dir resolution ---------------- */
static char gAssetDir[512] = "assets/";

static int fileExists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static void makeDir(const char *path) {
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

static void writeFileAtomic(const char *path, const unsigned char *data, long size) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(data, 1, (size_t)size, f);
    fclose(f);
}

/* Extract the embedded payload (if any) to <tmp>/cubicbattle4voxel/assets.
 * Returns 1 when the extracted tree contains the portrait textures. */
static int extractEmbeddedAssets(char *outDir, size_t outCap) {
#ifdef _WIN32
    char tmp[MAX_PATH];
    DWORD n = GetTempPathA((DWORD)sizeof(tmp), tmp);
    if (n == 0 || n >= sizeof(tmp)) return 0;
#else
    const char *tmp = "/tmp";
#endif
    char root[600];
    snprintf(root, sizeof(root), "%s/cubicbattle4voxel", tmp);
    makeDir(root);
    snprintf(gAssetDir, sizeof(gAssetDir), "%s/cubicbattle4voxel/assets", tmp);
    if (outDir) snprintf(outDir, outCap, "%s", gAssetDir);
    makeDir(gAssetDir);
    char sub[700];
    snprintf(sub, sizeof(sub), "%s/textures", gAssetDir); makeDir(sub);
    snprintf(sub, sizeof(sub), "%s/audio", gAssetDir); makeDir(sub);
    snprintf(sub, sizeof(sub), "%s/audio/sfx", gAssetDir); makeDir(sub);
    snprintf(sub, sizeof(sub), "%s/audio/tracks", gAssetDir); makeDir(sub);
    static const char *dirs[] = { "textures", "audio", "audio/sfx", "audio/tracks" };
    int extracted = 0;
    for (int d = 0; d < 4; d++) {
        char listing[4096];
        listing[0] = '\0';
        pc_embedded_dir_list(dirs[d], listing, sizeof(listing));
        char *save = NULL;
        char *line = strtok_r(listing, "\n", &save);
        while (line) {
            char name[512];
            snprintf(name, sizeof(name), "%s/%s", dirs[d], line);
            unsigned char *buf = NULL;
            long size = 0;
            if (pc_asset_read_embedded(name, &buf, &size) == 1 && buf) {
                char path[700];
                snprintf(path, sizeof(path), "%s/%s", gAssetDir, name);
                writeFileAtomic(path, buf, size);
                free(buf);
                extracted++;
            }
            line = strtok_r(NULL, "\n", &save);
        }
    }
    if (extracted == 0) return 0;
    snprintf(sub, sizeof(sub), "%s/textures/portrait_azum.png", gAssetDir);
    return fileExists(sub);
}

static void resolveAssets(const char *argv0) {
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", argv0 ? argv0 : "");
    char *slash = strrchr(buf, '/');
    char *bslash = strrchr(buf, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    if (slash) {
        *slash = 0;
        snprintf(gAssetDir, sizeof(gAssetDir), "%s/assets/", buf);
        char probe[600];
        snprintf(probe, sizeof(probe), "%stextures/portrait_azum.png", gAssetDir);
        if (fileExists(probe)) return;
        snprintf(gAssetDir, sizeof(gAssetDir), "%s/../assets/", buf);
        snprintf(probe, sizeof(probe), "%stextures/portrait_azum.png", gAssetDir);
        if (fileExists(probe)) return;
    }
    if (fileExists("voxel/assets/textures/portrait_azum.png")) { strcpy(gAssetDir, "voxel/assets/"); return; }
    if (fileExists("assets/textures/portrait_azum.png")) { strcpy(gAssetDir, "assets/"); return; }
    if (extractEmbeddedAssets(NULL, 0)) {
        return; /* gAssetDir points at the extracted cache */
    }
    strcpy(gAssetDir, "voxel/assets/");
}

static void dumpPPM(const char *path, const uint32_t *rgba, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        uint32_t px = rgba[i];
        unsigned char rgb[3] = { (unsigned char)((px >> 16) & 0xFF), (unsigned char)((px >> 8) & 0xFF), (unsigned char)(px & 0xFF) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* ================= Windows build ================= */
#ifdef _WIN32

static HWND gWnd;
static int gClientW = 1280, gClientH = 720;
static int gLocked = 0;
static int gLastMouseX = 0, gLastMouseY = 0;

static int renderToClient(int cx, int mode) {
    /* menu uses absolute, battle uses locked relative */
    return mode ? cx : (cx * 640 / (gClientW ? gClientW : 1));
}

static void applyCursorLock(void) {
    int wantLock = voxel_input_mode() == 1;
    if (wantLock != gLocked) {
        gLocked = wantLock;
        if (gLocked) {
            RECT rc; GetClientRect(gWnd, &rc);
            POINT center = { (rc.right + rc.left) / 2, (rc.bottom + rc.top) / 2 };
            ClientToScreen(gWnd, &center);
            SetCursorPos(center.x, center.y);
            ShowCursor(FALSE);
            RECT wr; GetWindowRect(gWnd, &wr);
            ClipCursor(&wr);
        } else {
            ShowCursor(TRUE);
            ClipCursor(NULL);
        }
    }
    if (gLocked) {
        POINT p;
        if (GetCursorPos(&p)) {
            RECT rc; GetClientRect(gWnd, &rc);
            POINT center = { (rc.right + rc.left) / 2, (rc.bottom + rc.top) / 2 };
            ClientToScreen(gWnd, &center);
            int dx = p.x - center.x, dy = p.y - center.y;
            if (dx || dy) {
                voxel_mouse_move((float)dx, (float)dy);
                SetCursorPos(center.x, center.y);
            }
        }
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_SIZE:
            gClientW = LOWORD(lp);
            gClientH = HIWORD(lp);
            return 0;
        case WM_KEYDOWN: {
            if (lp & 0x40000000) return 0; /* key repeat */
            switch (wp) {
                case 'W': voxel_key(VKEY_W, 1); break;
                case 'A': voxel_key(VKEY_A, 1); break;
                case 'S': voxel_key(VKEY_S, 1); break;
                case 'D': voxel_key(VKEY_D, 1); break;
                case VK_SPACE: voxel_key(VKEY_JUMP, 1); break;
                case 'E': voxel_key(VKEY_DASH, 1); break;
                case 'Q': voxel_key(VKEY_SUPER, 1); break;
                case VK_RETURN: voxel_key(VKEY_CONFIRM, 1); break;
                case VK_ESCAPE: voxel_key(VKEY_ESCAPE, 1); break;
                case VK_LEFT: voxel_key(VKEY_LEFT, 1); break;
                case VK_RIGHT: voxel_key(VKEY_RIGHT, 1); break;
                default: break;
            }
            return 0;
        }
        case WM_KEYUP: {
            switch (wp) {
                case 'W': voxel_key(VKEY_W, 0); break;
                case 'A': voxel_key(VKEY_A, 0); break;
                case 'S': voxel_key(VKEY_S, 0); break;
                case 'D': voxel_key(VKEY_D, 0); break;
                default: break;
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            int mx = (short)LOWORD(lp), my = (short)HIWORD(lp);
            if (voxel_input_mode() == 0) {
                voxel_mouse_pos((float)(mx * 640 / (gClientW ? gClientW : 1)), (float)(my * 360 / (gClientH ? gClientH : 1)));
            }
            (void)mx; (void)my;
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int mx = (short)LOWORD(lp), my = (short)HIWORD(lp);
            if (voxel_input_mode() == 0) {
                voxel_mouse_pos((float)(mx * 640 / (gClientW ? gClientW : 1)), (float)(my * 360 / (gClientH ? gClientH : 1)));
            }
            voxel_mouse_button(0, 1);
            return 0;
        }
        case WM_LBUTTONUP:
            voxel_mouse_button(0, 0);
            return 0;
        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmdLine, int showCmd) {
    (void)hPrev; (void)cmdLine;
    resolveAssets(__FILE__);
    if (!voxel_init(gAssetDir)) {
        MessageBoxA(NULL, "Failed to load assets (expected the assets/ folder next to the exe).", "Cubic Battle 4: Voxel", MB_ICONERROR);
        return 1;
    }
    voxelAudioInit(gAssetDir);
    WNDCLASSEXA wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "CubicBattle4Voxel";
    RegisterClassExA(&wc);
    gWnd = CreateWindowExA(0, "CubicBattle4Voxel", "Cubic Battle 4: Voxel",
                           WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                           gClientW, gClientH, NULL, NULL, hInst, NULL);
    ShowWindow(gWnd, showCmd);
    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = 640;
    bmi.bmiHeader.biHeight = -360; /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    MSG msg;
    DWORD last = GetTickCount();
    while (1) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        DWORD now = GetTickCount();
        float dt = (now - last) / 1000.0f;
        if (dt <= 0.0f) dt = 0.016f;
        last = now;
        applyCursorLock();
        voxelAudioPump();
        voxel_frame(dt);
        if (voxel_quit_requested()) break;
        int w, h;
        const uint32_t *fb = voxel_framebuffer(&w, &h);
        HDC dc = GetDC(gWnd);
        StretchDIBits(dc, 0, 0, gClientW, gClientH, 0, 0, w, h, fb, &bmi, DIB_RGB_COLORS, SRCCOPY);
        ReleaseDC(gWnd, dc);
        Sleep(1);
        if (voxel_quit_requested()) goto done;
    }
done:
    voxelAudioShutdown();
    voxel_shutdown();
    return 0;
}

#else /* ================= headless host ================= */

int main(int argc, char **argv) {
    resolveAssets(argv[0]);
    const char *prefix = "voxel_shot";
    int frames = 320;
    if (argc >= 2 && strcmp(argv[1], "--headless") == 0) {
        if (argc >= 3) prefix = argv[2];
        if (argc >= 4) frames = atoi(argv[3]);
    }
    if (!voxel_init(gAssetDir)) {
        fprintf(stderr, "voxel_init failed\n");
        return 1;
    }
    const float dt = 1.0f / 60.0f;
    char path[512];
    for (int f = 0; f < frames; f++) {
        /* scripted input timeline: pick ORDINARY (slot 3) with the mouse, then
         * click TO BATTLE with the mouse, then move + punch. */
        if (f == 10) voxel_mouse_pos(392.0f, 180.0f);
        if (f == 11) voxel_mouse_button(0, 1);
        if (f == 12) voxel_mouse_button(0, 0);
        if (f == 25) voxel_mouse_pos(320.0f, 317.0f);
        if (f == 26) voxel_mouse_button(0, 1);
        if (f == 27) voxel_mouse_button(0, 0);
        if (f >= 90 && f < 210) voxel_key(VKEY_W, 1);
        if (f == 210) voxel_key(VKEY_W, 0);
        if (f == 150 || f == 165 || f == 180) voxel_mouse_button(0, 1);
        if (f == 151 || f == 166 || f == 181) voxel_mouse_button(0, 0);
        if (f == 200) voxel_key(VKEY_DASH, 1);
        if (f == 260) voxel_mouse_button(0, 1);
        if (f == 261) voxel_mouse_button(0, 0);
        voxel_frame(dt);
        int w, h;
        const uint32_t *fb = voxel_framebuffer(&w, &h);
        if (f == 20) { snprintf(path, sizeof(path), "%s_menu.ppm", prefix); dumpPPM(path, fb, w, h); }
        if (f == 110) { snprintf(path, sizeof(path), "%s_intro.ppm", prefix); dumpPPM(path, fb, w, h); }
        if (f == 160) { snprintf(path, sizeof(path), "%s_punch.ppm", prefix); dumpPPM(path, fb, w, h); }
        if (f == 230) { snprintf(path, sizeof(path), "%s_battle.ppm", prefix); dumpPPM(path, fb, w, h); }
        if (f == frames - 1) { snprintf(path, sizeof(path), "%s_final.ppm", prefix); dumpPPM(path, fb, w, h); }
    }
    voxel_shutdown();
    printf("headless run OK (%d frames)\n", frames);
    return 0;
}
#endif
