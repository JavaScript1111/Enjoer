#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w = 600, screen_h = 480;
static double dt = 0.05;
static int shapes;
static double clamp(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
static void gray(uint32_t c) { assert((c & 255) == ((c >> 8) & 255) && (c & 255) == ((c >> 16) & 255)); ++shapes; }
static void rect(float x, float y, float w, float h, uint32_t c) { (void)x; (void)y; (void)w; (void)h; gray(c); }
static void roundrect(float x, float y, float w, float h, float r, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; gray(c); }
static void circle(float x, float y, float r, uint32_t c) { (void)x; (void)y; (void)r; gray(c); }
static void text_scaled(const char *s, float x, float y, uint32_t c, float z) { assert(s); (void)x; (void)y; (void)z; gray(c); }
static void ds_gfx_scissor(double x, double y, double w, double h) { (void)x; (void)y; (void)w; (void)h; }
#include "game/app_ui.inc"
static void tick(void) { for (int i = 0; i < 5; ++i) app_update(); }
static void touch_box(int button, int id) {
    AppBox b = app_box(button); float s = app_scale();
    float x = app_left()+(b.x+b.w/2)*s, y = app_top()+(b.y+b.h/2)*s;
    app_touch(x,y,0,id); app_touch(x,y,1,id);
}
int main(void) {
    app_reset(); app_draw(); assert(shapes > 0 && app_page == APP_HOME);
    app_touch(100,270,0,1); assert(app_pressed == APP_OPEN_SETTINGS && app_ripple_button == APP_OPEN_SETTINGS);
    app_draw(); app_touch(590,20,1,1); tick(); assert(app_page == APP_HOME);
    app_touch(100,270,0,1); app_touch(0,0,3,1); tick(); assert(app_page == APP_HOME && app_pointer == -1);
    touch_box(APP_OPEN_SETTINGS,1); assert(app_page == APP_HOME); tick(); assert(app_page == APP_SETTINGS);
    touch_box(APP_TOGGLE_ANIMATION,1); tick(); assert(!app_animations);
    touch_box(APP_TOGGLE_ANIMATION,1); assert(app_animations);
    assert(app_back() && app_page == APP_HOME && !app_back());
    touch_box(APP_OPEN_ABOUT,2); tick(); assert(app_page == APP_ABOUT);
    assert(app_back() && app_page == APP_HOME);
    screen_w = 360; screen_h = 720;
    touch_box(APP_OPEN_SETTINGS,3); tick(); assert(app_page == APP_SETTINGS);
    app_draw(); touch_box(APP_BACK,3); tick(); assert(app_page == APP_HOME);
    puts("app UI controls, ripple and grayscale: OK");
}
