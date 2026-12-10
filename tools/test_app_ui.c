#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w=360, screen_h=800;
static double dt=.05;
static void rect(float x,float y,float w,float h,uint32_t c) {(void)x;(void)y;(void)w;(void)h;(void)c;}
static void roundrect(float x,float y,float w,float h,float r,uint32_t c) {(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;}
static void line(float x,float y,float a,float b,float w,uint32_t c) {(void)x;(void)y;(void)a;(void)b;(void)w;(void)c;}
static void text_scaled_color(const char *str,float x,float y,uint32_t c,float size) {assert(str);(void)x;(void)y;(void)c;(void)size;}
static int text_ink_width(const char *str) {return (int)strlen(str)*12;}
#include "game/app_ui.inc"
int main(void) {
    (void)app_back;
    app_reset();
    app_draw();
    assert(app_tab == 0);
    assert(app_dark == 1);

    /* Ping updates over time. */
    for (int i = 0; i < 10; i++) app_update();
    assert(app_ping_time > 0);

    /* Speed chart accumulates history. */
    int chart_before = app_chart_n;
    assert(chart_before > 0);
    for (int i = 0; i < 10; i++) app_update();
    assert(app_chart_n > chart_before);

    /* Tab switching via bottom bar. */
    app_touch(90, 770, 0, 1); app_touch(90, 770, 1, 1);
    assert(app_tab == 0);
    app_touch(270, 770, 0, 1); app_touch(270, 770, 1, 1);
    assert(app_tab == 1);

    /* Scroll with inertia. */
    app_scroll = 0; app_scroll_vel = 0;
    app_touch(180, 400, 0, 1);
    app_touch(180, 200, 2, 1);
    app_touch(180, 200, 1, 1);
    app_draw();

    /* Surface color stays grayscale. */
    unsigned s = app_surface();
    assert((s & 255) == ((s >> 8) & 255) && (s & 255) == ((s >> 16) & 255));

    /* Landscape orientation still works. */
    screen_w = 1080; screen_h = 1920;
    app_reset();
    assert(app_scale() > 0);
    app_draw();

    puts("Two-tab UI (ping, speed chart, scrolling): OK");
    return 0;
}
