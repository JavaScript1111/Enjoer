#include <math.h>
#include "engine/runtime.h"
#include "game/scene3d/minecraft.h"

/* Standalone Minecraft-like mode. The old Drive demo is intentionally gone. */
static int mc_move_pointer = -1;
static int mc_look_pointer = -1;
static float mc_move_origin_x;
static float mc_move_origin_y;
static float mc_move_forward;
static float mc_move_right;
static float mc_last_look_x;
static float mc_last_look_y;
static float mc_look_travel;

static void mc_input_reset(void) {
    mc_move_pointer = -1;
    mc_look_pointer = -1;
    mc_move_forward = 0.0f;
    mc_move_right = 0.0f;
    mc_look_travel = 0.0f;
}

void game_init(AAssetManager *assets) {
    ds_set_asset_manager(assets);
    mc_input_reset();
    mc_world_init(&g_world, 42);
}

void game_reset(void) {
    mc_input_reset();
    mc_world_init(&g_world, 42);
}

void game_update(void) {
    /* mc_move adds acceleration, so scale by frame time for stable controls. */
    mc_move(&g_world, mc_move_forward * (float)dt * 18.0f,
            mc_move_right * (float)dt * 18.0f);
    mc_world_update(&g_world, dt);
}

void game_draw(Buffer *buffer) {
    (void)buffer;
    /* The old corridor shader produced noise and huge per-frame meshes on
     * phones. Use the bounded voxel projection on the stable solid pipeline. */
    mc_draw_world(&g_world);
    mc_draw_hud(&g_world);
}

int game_back(void) {
    /* Let NativeActivity close normally. */
    return 0;
}

void game_bye(void) {
    mc_input_reset();
}

void game_touch(float x, float y, int action, int pointer_id) {
    const float w = screen_w > 0 ? (float)screen_w : 1.0f;
    const float h = screen_h > 0 ? (float)screen_h : 1.0f;

    /* Android actions: DOWN=0, UP=1, MOVE=2. Left side walks, right side looks. */
    if (action == 0) {
        if (x < w * 0.45f && mc_move_pointer < 0) {
            mc_move_pointer = pointer_id;
            mc_move_origin_x = x;
            mc_move_origin_y = y;
            mc_move_forward = 0.0f;
            mc_move_right = 0.0f;
        } else if (mc_look_pointer < 0) {
            mc_look_pointer = pointer_id;
            mc_last_look_x = x;
            mc_last_look_y = y;
            mc_look_travel = 0.0f;
        }
        return;
    }

    if (action == 2) {
        if (pointer_id == mc_move_pointer) {
            float radius = fmaxf(48.0f, h * 0.13f);
            float dx = (x - mc_move_origin_x) / radius;
            float dy = (y - mc_move_origin_y) / radius;
            float length = sqrtf(dx * dx + dy * dy);
            if (length > 1.0f) { dx /= length; dy /= length; }
            mc_move_right = dx;
            mc_move_forward = -dy;
        } else if (pointer_id == mc_look_pointer) {
            float dx = x - mc_last_look_x;
            float dy = y - mc_last_look_y;
            mc_look(&g_world, dx * 0.0045f, dy * 0.0045f);
            mc_look_travel += fabsf(dx) + fabsf(dy);
            mc_last_look_x = x;
            mc_last_look_y = y;
        }
        return;
    }

    if (action == 1) {
        if (pointer_id == mc_move_pointer) {
            mc_move_pointer = -1;
            mc_move_forward = 0.0f;
            mc_move_right = 0.0f;
        } else if (pointer_id == mc_look_pointer) {
            /* Short taps: world=break, lower middle=jump, lower right=place. */
            if (mc_look_travel < 18.0f) {
                if (y > h * 0.68f && x > w * 0.78f)
                    mc_place(&g_world, g_world.player.selected_block);
                else if (y > h * 0.68f && x > w * 0.60f)
                    mc_jump(&g_world);
                else
                    mc_break(&g_world);
            }
            mc_look_pointer = -1;
            mc_look_travel = 0.0f;
        }
    }
}
