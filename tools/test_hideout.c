#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w = 800, screen_h = 450;
static double dt = 0.05;
static int rects, texts;
static double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static void rect(float x, float y, float w, float h, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; ++rects; }
static void circle(float x, float y, float r, uint32_t c) { (void)x; (void)y; (void)r; (void)c; }
static void line(float x, float y, float x2, float y2, float w, uint32_t c) { (void)x; (void)y; (void)x2; (void)y2; (void)w; (void)c; }
static void text_scaled(const char *s, float x, float y, uint32_t c, float scale) { (void)x; (void)y; (void)c; (void)scale; assert(s); ++texts; }
static int text_ink_width(const char *s) { return (int)strlen(s) * 16; }
#include "game/hideout.inc"
static void press(float x, float y) { hide_touch(x,y,0,1); hide_touch(x,y,1,1); }
int main(void) {
    hide_reset(); hide_draw(); assert(hide_state == HIDE_STORY && rects && texts);
    press(5,5); assert(hide_state == HIDE_STORY);
    press(400,400); assert(hide_state == HIDE_WAITING && !hide_light);
    press(580,400); assert(hide_state == HIDE_WAITING && hide_notice_time > 0);
    press(210,400); assert(hide_light);
    press(210,400); assert(!hide_light);
    press(210,400); assert(hide_light);
    press(580,400); assert(hide_state == HIDE_ARREST);
    for (int i = 0; i < 55; ++i) hide_update();
    assert(hide_state == HIDE_END);
    hide_draw(); press(400,400); assert(hide_state == HIDE_STORY && !hide_light);
    screen_w = 360; screen_h = 640;
    float s = hide_scale(), l = hide_left(), t = hide_top();
    press(l+400*s,t+400*s); assert(hide_state == HIDE_WAITING);
    press(l+210*s,t+400*s); assert(hide_light);
    press(l+580*s,t+400*s); assert(hide_state == HIDE_ARREST);
    hide_touch(0,0,3,1); assert(hide_state == HIDE_ARREST);
    puts("2D hideout story and controls: OK");
}
