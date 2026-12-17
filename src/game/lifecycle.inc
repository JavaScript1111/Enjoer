#include <math.h>
#include "engine/runtime.h"
#include "game/scene3d/minecraft.h"

/* Minecraft mode integration. */
static int mc_mode = 0;
static float mc_last_touch_x = 0.0f;
static float mc_last_touch_y = 0.0f;
static int mc_touch_pointer = -1;

static int state_ready;

void game_init(AAssetManager *assets) {
    ds_set_asset_manager(assets);
    if (!state_ready) {
        state_create();
        state_ready = 1;
    }
    app_reset();
    mc_world_init(&g_world, 42);
}

void game_reset(void) {
    if (state_ready)
        state_destroy();
    snd_stop(DISCO_MUSIC);
    state_create();
    admin_cmd_reset();
    state_ready = 1;
    app_reset();
    mc_world_init(&g_world, 42);
}

void game_update(void) {
    if (mc_mode) {
        /* Minecraft: update physics using dt and joystick input. */
        mc_world_update(&g_world, dt);
        /* Joystick: forward from -joy.oy, strafe from joy.ox. */
        float forward = -(float)joy.oy * 0.5f;
        float right = (float)joy.ox * 0.5f;
        mc_move(&g_world, forward, right);
        if (joy.r > 0 && sqrt(joy.ox * joy.ox + joy.oy * joy.oy) > joy.r * 0.5f) {
            mc_jump(&g_world);
        }
        if (g_world.player.break_block) mc_break(&g_world);
        if (g_world.player.place_block) mc_place(&g_world, g_world.player.selected_block);
        return;
    }
    app_update();
}

void game_draw(Buffer *buffer) {
    (void)buffer;
    if (mc_mode) {
        /* Push the 3D minecraft command with current camera state. */
        ds_gfx_minecraft(g_world.player.x, g_world.player.z,
                         g_world.player.yaw, g_world.player.pitch);
        mc_draw_hud(&g_world);
        return;
    }
    app_draw();
}

int game_back(void) {
    if (mc_mode) {
        mc_mode = 0;
        return 1;
    }
    return app_back();
}

void game_bye(void) {
    /* Offline mode does not create or flush a legacy account. */
}

void game_touch(float x, float y, int action, int pointer_id) {
    /* Top-right corner tap always enters minecraft mode. */
    if (action == 0 && !mc_mode && x > (float)screen_w - 60.0f && y < 60.0f) {
        mc_mode = 1;
        mc_world_init(&g_world, 42);
        mc_touch_pointer = pointer_id;
        mc_last_touch_x = x;
        mc_last_touch_y = y;
        return;
    }
    if (mc_mode) {
        float vx = x / (float)screen_w;
        float vy = y / (float)screen_h;
        if (action == 0) {
            /* Touch started. */
            mc_touch_pointer = pointer_id;
            mc_last_touch_x = x;
            mc_last_touch_y = y;
            /* Left half: place block, right half: break block. */
            if (vx < 0.5f) {
                g_world.player.place_block = 1;
            } else {
                g_world.player.break_block = 1;
            }
            /* Top-left corner tap toggles out of minecraft mode. */
            if (x < 60.0f && y < 60.0f) {
                mc_mode = 0;
                mc_touch_pointer = -1;
                return;
            }
        } else if (action == 1 && pointer_id == mc_touch_pointer) {
            /* Touch moved: look around. */
            float dx = (x - mc_last_touch_x) * 0.005f;
            float dy = (y - mc_last_touch_y) * 0.005f;
            mc_look(&g_world, dx, dy);
            mc_last_touch_x = x;
            mc_last_touch_y = y;
        } else if (action == 2 && pointer_id == mc_touch_pointer) {
            /* Touch ended. */
            g_world.player.break_block = 0;
            g_world.player.place_block = 0;
            mc_touch_pointer = -1;
        }
        return;
    }
    mouse_clicked = action == 0;
    if (action == 0) {
        ds_mouse_x = x;
        ds_mouse_y = y;
    }
    app_touch(x, y, action, pointer_id);
}
