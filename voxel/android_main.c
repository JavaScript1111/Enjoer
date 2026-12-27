/* android_main.c - Cubic Battle 4: Voxel, Android NativeActivity entry.
 *
 * Same shape as the Cubic Battle 4 Android entry: the shared ds_vk_* engine
 * (Vulkan on Android) is compiled into this translation unit via
 * engine/graphics.c, the game renders 640x360 into sw3d's software framebuffer
 * each frame, and that framebuffer is pushed through the ordinary texture
 * pipeline (ds_tex_from_rgba + tex_stretch) - so the frame is presented by
 * CB4's Vulkan backend (swapchain, pipelines, present), exactly like the PC
 * build mirrors CB4's software-framebuffer-on-PC design.
 *
 * Java is intentionally not used: the APK carries android.app.NativeActivity
 * with hasCode=false, android:hasCode on an app without Java code.
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <android_native_app_glue.h>
#include "engine/runtime.h"
#include "engine/network.h"
#include "voxel.h"
#include <android/input.h>
#include <android/keycodes.h>
#include <android/native_activity.h>
#include <android/asset_manager.h>
#include <errno.h>
#include <fcntl.h>
#include <jni.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

void voxelAudioInit(const char *assetBase);
void voxelAudioPump(void);
void voxelAudioShutdown(void);

static struct android_app *ui_app;
static int phys_w = 0, phys_h = 0;
static uint64_t prev_frame_ns = 0;
double dt = 1.0 / 60.0;
static int game_ready = 0;
static char extracted_root[512] = {0};

static uint64_t monotonic_ns(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
        return 0;
    return (uint64_t)now.tv_sec * 1000000000ull + (uint64_t)now.tv_nsec;
}

static void apply_screen_size(void) {
    if (phys_w < 1 || phys_h < 1)
        return;
    screen_w = phys_w;
    screen_h = phys_h;
}

static void make_dir(const char *path) {
    if (!path || !*path)
        return;
    char buf[700];
    snprintf(buf, sizeof(buf), "%s", path);
    for (char *p = buf + 1; *p; p++) {
        if (*p != '/')
            continue;
        *p = '\0';
        mkdir(buf, 0755);
        *p = '/';
    }
    mkdir(buf, 0755);
}

static int copy_asset(AAssetManager *mgr, const char *name, const char *destDir) {
    AAsset *a = AAssetManager_open(mgr, name, AASSET_MODE_STREAMING);
    if (!a)
        return 0;
    off_t len = AAsset_getLength(a);
    char path[700];
    snprintf(path, sizeof(path), "%s/%s", destDir, name);
    char parent[700];
    snprintf(parent, sizeof(parent), "%s", path);
    char *slash = strrchr(parent, '/');
    if (slash) {
        *slash = '\0';
        make_dir(parent);
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        AAsset_close(a);
        return 0;
    }
    char buf[8192];
    ssize_t total = 0, n;
    while ((n = AAsset_read(a, buf, sizeof(buf))) > 0) {
        if (fwrite(buf, 1, (size_t)n, f) != (size_t)n) {
            fclose(f);
            AAsset_close(a);
            return 0;
        }
        total += n;
    }
    fclose(f);
    AAsset_close(a);
    return total == (ssize_t)len ? 1 : 0;
}

/* Pull the whole voxel asset tree out of the APK into the private files
 * directory once; the game then reads plain paths like on PC. */
static int extract_assets(AAssetManager *mgr) {
    const char *base = ui_app && ui_app->activity ? ui_app->activity->internalDataPath : NULL;
    if (!base || !*base)
        return 0;
    snprintf(extracted_root, sizeof(extracted_root), "%s/voxel-assets", base);
    if (extracted_root[strlen(extracted_root) - 1] == '/')
        extracted_root[strlen(extracted_root) - 1] = '\0';
    /* Always re-extract: ~2 MB, a few ms at launch, and app updates can never
     * serve stale assets. */
    make_dir(extracted_root);
    static const char *dirs[] = { "textures", "audio/sfx", "audio/tracks" };
    int copied = 0;
    for (int d = 0; d < 3; d++) {
        AAssetDir *dir = AAssetManager_openDir(mgr, dirs[d]);
        if (!dir)
            continue;
        const char *name;
        while ((name = AAssetDir_getNextFileName(dir)) != NULL) {
            char rel[512];
            snprintf(rel, sizeof(rel), "%s/%s", dirs[d], name);
            if (copy_asset(mgr, rel, extracted_root))
                copied++;
        }
        AAssetDir_close(dir);
    }
    if (copied == 0)
        return 0;
    return 1;
}

static int vkey_from_android(int32_t keyCode) {
    switch (keyCode) {
        case AKEYCODE_W: return VKEY_W;
        case AKEYCODE_A: return VKEY_A;
        case AKEYCODE_S: return VKEY_S;
        case AKEYCODE_D: return VKEY_D;
        case AKEYCODE_SPACE: return VKEY_JUMP;
        case AKEYCODE_E: return VKEY_DASH;
        case AKEYCODE_Q: return VKEY_SUPER;
        case AKEYCODE_ENTER:
        case AKEYCODE_NUMPAD_ENTER: return VKEY_CONFIRM;
        case AKEYCODE_DPAD_LEFT: return VKEY_LEFT;
        case AKEYCODE_DPAD_RIGHT: return VKEY_RIGHT;
        case AKEYCODE_DPAD_UP: return VKEY_W;
        case AKEYCODE_DPAD_DOWN: return VKEY_S;
        case AKEYCODE_ESCAPE:
        case AKEYCODE_BACK: return VKEY_ESCAPE;
        default: return -1;
    }
}

static int32_t touch_id_of(const AInputEvent *event, size_t idx) {
    return AMotionEvent_getPointerId(event, (int32_t)idx);
}

static float touch_x_of(const AInputEvent *event, size_t idx) {
    if (phys_w < 1) return AMotionEvent_getX(event, (int32_t)idx);
    return AMotionEvent_getX(event, (int32_t)idx) * 640.0f / (float)phys_w;
}

static float touch_y_of(const AInputEvent *event, size_t idx) {
    if (phys_h < 1) return AMotionEvent_getY(event, (int32_t)idx);
    return AMotionEvent_getY(event, (int32_t)idx) * 360.0f / (float)phys_h;
}

static int handle_motion(AInputEvent *event) {
    int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    size_t count = (size_t)AMotionEvent_getPointerCount(event);
    if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        size_t idx = (size_t)((AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> 8);
        voxel_touch(touch_id_of(event, idx), touch_x_of(event, idx), touch_y_of(event, idx), 0);
        return 1;
    }
    if (action == AMOTION_EVENT_ACTION_MOVE) {
        for (size_t i = 0; i < count; i++)
            voxel_touch(touch_id_of(event, i), touch_x_of(event, i), touch_y_of(event, i), 1);
        return 1;
    }
    if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_POINTER_UP ||
        action == AMOTION_EVENT_ACTION_CANCEL) {
        size_t idx = (size_t)((AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> 8);
        voxel_touch(touch_id_of(event, idx), touch_x_of(event, idx), touch_y_of(event, idx), 2);
        return 1;
    }
    return 0;
}

static int32_t handle_input(struct android_app *app, AInputEvent *event) {
    (void)app;
    int32_t type = AInputEvent_getType(event);
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t action = AKeyEvent_getAction(event);
        int32_t code = AKeyEvent_getKeyCode(event);
        int vkey = vkey_from_android(code);
        if (vkey < 0)
            return 0;
        if (action == AKEY_EVENT_ACTION_DOWN)
            voxel_key(vkey, 1);
        else if (action == AKEY_EVENT_ACTION_UP)
            voxel_key(vkey, 0);
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        if (AInputEvent_getSource(event) & AINPUT_SOURCE_TOUCHSCREEN)
            return handle_motion(event);
        /* joystick / dpad look: treat primary stick as move, skip otherwise */
        return 0;
    }
    return 0;
}

static void handle_cmd(struct android_app *app, int32_t command) {
    switch (command) {
        case APP_CMD_INIT_WINDOW: {
            if (!app->window)
                break;
            phys_w = ANativeWindow_getWidth(app->window);
            phys_h = ANativeWindow_getHeight(app->window);
            apply_screen_size();
            AAssetManager *amgr = app->activity ? app->activity->assetManager : NULL;
            char root[512];
            if (amgr && extract_assets(amgr))
                snprintf(root, sizeof(root), "%s/", extracted_root);
            else
                snprintf(root, sizeof(root), "%s/voxel-assets/", app->activity && app->activity->internalDataPath ? app->activity->internalDataPath : "");
            if (!game_ready) {
                voxel_set_touch_buttons(1);
            if (!voxel_init(root)) {
                    ds_log_err("voxel_init failed (root %s)", root);
                    break;
                }
                voxelAudioInit(root);
                game_ready = 1;
            }
            if (!ds_graphics_init(amgr, app->window)) {
                ds_log_err("graphics init failed");
                game_ready = 0;
                break;
            }
            prev_frame_ns = 0;
            break;
        }
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_CONTENT_RECT_CHANGED:
        case APP_CMD_CONFIG_CHANGED:
            if (app->window) {
                phys_w = ANativeWindow_getWidth(app->window);
                phys_h = ANativeWindow_getHeight(app->window);
                apply_screen_size();
            }
            break;
        case APP_CMD_TERM_WINDOW:
            if (game_ready)
                ds_graphics_cancel_frame();
            ds_graphics_shutdown();
            voxelAudioShutdown();
            voxel_shutdown();
            game_ready = 0;
            break;
        default:
            break;
    }
}

void android_main(struct android_app *app) {
    ui_app = app;
    app->onAppCmd = handle_cmd;
    app->onInputEvent = handle_input;

    while (!app->destroyRequested) {
        int events;
        struct android_poll_source *source;
        int timeout = game_ready ? 0 : -1;
        if (ALooper_pollAll(timeout, NULL, &events, (void **)&source) >= 0) {
            if (source)
                source->process(app, source);
            if (app->destroyRequested)
                break;
        }
        if (!app->window || !game_ready)
            continue;
        if (voxel_quit_requested()) {
            app->destroyRequested = 1;
            continue;
        }
        apply_screen_size();
        uint64_t now = monotonic_ns();
        dt = prev_frame_ns ? (double)(now - prev_frame_ns) / 1e9 : 1.0 / 60.0;
        if (dt < 0.0) dt = 0.0;
        if (dt > 0.1) dt = 0.1;
        prev_frame_ns = now;

        voxel_frame((float)dt);
        voxelAudioPump();

        Buffer frame;
        frame.pixels = NULL;
        frame.width = screen_w;
        frame.height = screen_h;
        frame.stride = screen_w;
        if (frame.width <= 0 || frame.height <= 0)
            continue;
        if (!ds_graphics_begin_frame(&frame))
            continue;
        int w = 0, h = 0;
        const uint32_t *fb = voxel_framebuffer(&w, &h);
        if (fb && w > 0 && h > 0 && ds_tex_from_rgba("voxelfb", fb, w, h)) {
            float scale = (float)frame.height / (float)h;
            float wScale = (float)frame.width / (float)w;
            if (wScale < scale) scale = wScale;
            float drawW = (float)w * scale, drawH = (float)h * scale;
            float left = ((float)frame.width - drawW) * 0.5f, top = ((float)frame.height - drawH) * 0.5f;
            tex_stretch(left, top, "voxelfb", 0.0f, scale, scale);
        }
        ds_graphics_end_frame();
    }
    if (game_ready) {
        ds_graphics_shutdown();
        voxelAudioShutdown();
        voxel_shutdown();
        game_ready = 0;
    }
}

#include "engine/graphics.c"
#include "engine/network.c"
