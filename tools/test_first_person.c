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
static void ds_gfx_corridor(float x, float z, float yaw, float pitch, int level, float cabinet, int wire) {
    (void)x; (void)z; (void)yaw; (void)cabinet; (void)wire; scene_pitch = pitch; scene_level = level;
}
static void rect(float x, float y, float w, float h, uint32_t c) {
    (void)x; (void)y; (void)w; (void)h; (void)c;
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
    assert(scene_level == 0 && scene_pitch == 0 && draws == 5);
    fp_touch(500, 180, 0, 1); fp_touch(500, 100, 2, 1);
    assert(fp_pitch > 0.3f);
    fp_draw(); assert(scene_pitch > 0.3f);
    fp_touch(500, 1200, 2, 1); assert(fp_pitch == -1.35f);
    fp_touch(500, -1200, 2, 1); assert(fp_pitch == 1.35f);
    fp_touch(500, -1200, 1, 1);
    fp_reset(); joy.dy = -1; fp_z = 47.3f; fp_update();
    assert(fp_level == 0 && fp_transition > 0 && joy.dy == 0);
    for (int i = 0; i < 10; ++i) fp_update();
    assert(fp_level == 1 && fp_z == 1);
    fp_draw(); assert(scene_level == 1);
    for (int i = 0; i < 11; ++i) fp_update();
    assert(fp_transition == 0);
    fp_reset(); fp_x = 1; fp_z = 47.3f; joy.dy = -1; fp_update();
    assert(fp_level == 0);
    fp_level = 1; fp_x = 0; fp_z = 3.0f; fp_yaw = 0; joy.dy = -1; fp_update();
    assert(fp_cabinet == 0);
    fp_z = 6.70f; fp_update();
    assert(fp_cabinet_moving && fp_z <= 6.81f);
    float speed = fp_cabinet_velocity;
    joy.dy = 0; fp_update(); assert(fp_cabinet_velocity < speed);
    joy.dy = -1;
    for (int i = 0; i < 100; ++i) fp_update();
    assert(fp_cabinet > 1.30f && fp_z > 8.0f && fp_level == 1);
    assert(fp_z > 14.0f);
    fp_wire = 0; fp_x = 2; fp_z = 21; fp_yaw = 0; fp_interact(); assert(fp_wire == 0);
    fp_x = -2; fp_yaw = 3.14159265f; fp_interact(); assert(fp_wire == 0);
    fp_yaw = 0;
    float ur = fp_use_radius(), ux = screen_w - ur*1.4f, uy = screen_h - ur*1.4f;
    fp_touch(ux, uy, 0, 77); fp_touch(ux, uy, 1, 77); assert(fp_wire == 1);
    fp_interact(); assert(fp_wire == 1);
    fp_x = 2; fp_touch(ux, uy, 0, 77); fp_touch(ux, uy, 1, 77); assert(fp_wire == 2);
    fp_interact(); assert(fp_wire == 2);
    fp_x = 0; fp_z = 0.3f; joy.dy = 1; fp_update();
    assert(fp_transition > 0);
    for (int i = 0; i < 10; ++i) fp_update();
    assert(fp_level == 0 && fp_z == 47.0f && fp_wire == 2);
    fp_touch(500,180,0,2); joy.dx = 1; fp_touch(0,0,3,2);
    assert(fp_look_id == -1 && joy.dx == 0);
    puts("first-person controls and levels: OK");
    return 0;
}
