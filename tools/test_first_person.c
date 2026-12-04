#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

typedef struct { float x,y,dx,dy,ox,oy,r; } Joy;
static Joy joy;
static int screen_w = 640, screen_h = 360;
static double dt = 0.05;
static int scene_level, draws;
static float scene_pitch;
static double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static void drop_joy(void) { joy.dx = joy.dy = joy.ox = joy.oy = 0; }
static void joy_touch(double x, double y, double action, double id) {
    (void)x; (void)y; (void)action; (void)id;
}
static void ds_gfx_corridor(float x, float z, float yaw, float pitch, int level) {
    (void)x; (void)z; (void)yaw; scene_pitch = pitch; scene_level = level;
}
static void check_gray(uint32_t c) {
    assert(((c >> 16) & 255) == ((c >> 8) & 255));
    assert(((c >> 8) & 255) == (c & 255));
    assert((c >> 24) == 255);
    ++draws;
}
static void circle(float x, float y, float r, uint32_t c) { (void)x; (void)y; (void)r; check_gray(c); }
static void ring(float x, float y, float r, float t, uint32_t c) { (void)x; (void)y; (void)r; (void)t; check_gray(c); }
static void text_scaled(const char *s, float x, float y, uint32_t c, float sc) {
    (void)x; (void)y; (void)c; (void)sc; assert(strstr(s,"DRAG") == NULL);
}
#include "game/first_person.inc"

int main(void) {
    fp_reset(); fp_draw();
    assert(scene_level == 0 && scene_pitch == 0 && draws == 3);
    fp_touch(500, 180, 0, 1); fp_touch(500, 100, 2, 1);
    assert(fp_pitch > 0.3f);
    fp_draw(); assert(scene_pitch > 0.3f);
    fp_touch(500, 1200, 2, 1); assert(fp_pitch == -1.35f);
    fp_touch(500, -1200, 2, 1); assert(fp_pitch == 1.35f);
    fp_touch(500, -1200, 1, 1);
    fp_reset(); joy.dy = -1; fp_z = 47.3f; fp_update();
    assert(fp_level == 1 && fp_z == 1 && joy.dy == 0);
    fp_draw(); assert(scene_level == 1);
    fp_reset(); fp_x = 1; fp_z = 47.3f; joy.dy = -1; fp_update();
    assert(fp_level == 0);
    fp_level = 1; fp_x = 0; fp_z = 7.74f; fp_yaw = 0; joy.dy = -1; fp_update();
    assert(fp_z <= 7.75f && fp_level == 1);
    fp_touch(500,180,0,2); joy.dx = 1; fp_touch(0,0,3,2);
    assert(fp_look_id == -1 && joy.dx == 0);
    puts("first-person controls and levels: OK");
    return 0;
}
