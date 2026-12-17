#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w=1920, screen_h=1080;
static double dt=.05;
static void roundrect(float x,float y,float w,float h,float r,uint32_t c) {(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;}
static void text_scaled_color(const char *str,float x,float y,uint32_t c,float size) {assert(str);(void)x;(void)y;(void)c;(void)size;}
static int text_ink_width(const char *str) {return (int)strlen(str)*12;}
static void ds_gfx_corridor(float x,float z,float yaw,float pitch,int level,float cabinet,int wire) {(void)x;(void)z;(void)yaw;(void)pitch;(void)level;(void)cabinet;(void)wire;}
#include "game/app_ui.inc"
int main(void) {
    (void)app_back;

    /* Reset should initialize driving screen. */
    app_reset();
    assert(game_screen == SCR_DRIVING);
    assert(game_running == 1);
    assert(game_crashed == 0);
    assert(game_car_z == 5.0f);
    assert(game_speed == 60.0f);

    /* Draw should not crash. */
    app_draw();

    /* Update advances distance and speed. */
    float dist_before = game_distance;
    float speed_before = game_speed;
    for (int i = 0; i < 100; i++) app_update();
    assert(game_distance > dist_before);
    assert(game_speed >= speed_before);

    /* Steering: touch left side moves steer target. */
    app_touch(200, 500, 0, 1);   /* touch down on left */
    app_touch(200, 500, 2, 1);   /* drag */
    assert(game_steer_target < 0.0f);

    app_touch(1600, 500, 0, 1);  /* touch down on right */
    app_touch(1600, 500, 2, 1);  /* drag */
    assert(game_steer_target > 0.0f);

    /* Right tap toggles speed. */
    game_speed = 60.0f;
    app_touch(1600, 500, 0, 1); app_touch(1600, 500, 1, 1);
    assert(game_speed == 120.0f);
    app_touch(1600, 500, 0, 1); app_touch(1600, 500, 1, 1);
    assert(game_speed == 60.0f);

    /* Crash: force an enemy car into the player. */
    app_reset();
    for (int i = 0; i < MAX_CARS; i++) {
        if (!cars[i].active) {
            cars[i].active = 1;
            cars[i].x = game_car_x;
            cars[i].z = game_car_z + 1.0f;
            cars[i].w = 1.0f;
            break;
        }
    }
    app_update();
    assert(game_crashed == 1);
    assert(game_running == 0);
    assert(game_screen == SCR_GAME_OVER);

    /* Game over: draw then tap to restart. */
    app_draw();
    assert(game_screen == SCR_GAME_OVER);
    app_draw();
    app_touch(960, 540, 1, 1);
    assert(game_screen == SCR_DRIVING);
    assert(game_running == 1);
    assert(game_crashed == 0);

    /* Portrait: no crash. */
    screen_w = 1080; screen_h = 1920;
    app_reset();
    app_draw();
    for (int i = 0; i < 50; i++) app_update();

    puts("Enjoer Drive (endless car game, steering, crash, restart): OK");
    return 0;
}
