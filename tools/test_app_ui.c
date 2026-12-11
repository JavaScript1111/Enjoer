#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w=1280, screen_h=720;
static double dt=.05;
static void roundrect(float x,float y,float w,float h,float r,uint32_t c) {(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;}
static void text_scaled_color(const char *str,float x,float y,uint32_t c,float size) {assert(str);(void)x;(void)y;(void)c;(void)size;}
static int text_ink_width(const char *str) {return (int)strlen(str)*12;}
#include "game/app_ui.inc"
int main(void) {
    (void)app_back;
    app_reset();
    app_draw();
    assert(game_screen == SCR_LOBBY);
    assert(game_mode == MODE_CAMPAIGN);

    /* Start campaign: tap first mode button (y = h*0.45f + bh/2 + 6). */
    float bw = screen_w * 0.5f, bx = screen_w * 0.25f;
    float by = screen_h * 0.45f + 70.0f / 2.0f + 6;
    app_touch(bx + bw / 2.0f, by, 0, 1);
    app_touch(bx + bw / 2.0f, by, 1, 1);
    assert(game_mode == MODE_CAMPAIGN);
    assert(game_screen == SCR_WORLD);
    assert(game_running == 1);

    /* Simulate several days. */
    for (int i = 0; i < 200; i++) app_update();
    assert(game_day > 1);
    assert(game_dna > 50);

    /* Buy cough symptom: switch to symptoms screen. */
    app_touch(screen_w - 150, screen_h * 0.45f + 30 + 4, 0, 1);
    app_touch(screen_w - 150, screen_h * 0.45f + 30 + 4, 1, 1);
    assert(game_screen == SCR_SYMPTOMS);

    /* Buy cough (index 0): grid cell at sx=60,sy=160,cell=220. */
    float dna_before = game_dna;
    int cost0 = symptom_cost[0];
    assert(dna_before >= cost0);
    float cx = 60 + 0 * 220 + (220 - 20) / 2.0f;
    float cy = 160 + 0 * 220 + (220 - 20) / 2.0f;
    app_touch(cx, cy, 0, 1);
    app_touch(cx, cy, 1, 1);
    assert(game_symptom_owned[0] == 1);
    assert(game_dna == dna_before - cost0);

    /* Back to world. */
    app_touch(130, screen_h - 90 + 25 + 4, 0, 1);
    app_touch(130, screen_h - 90 + 25 + 4, 1, 1);
    assert(game_screen == SCR_WORLD);

    /* Game over via cure = 100. */
    game_cure = 100.0f;
    game_lost = 1;
    game_running = 0;
    game_screen = SCR_GAME_OVER;
    app_draw();

    /* Restart from game over. */
    app_touch(screen_w * 0.5f, screen_h * 0.72f + 70.0f / 2.0f + 6, 0, 1);
    app_touch(screen_w * 0.5f, screen_h * 0.72f + 70.0f / 2.0f + 6, 1, 1);
    assert(game_screen == SCR_LOBBY);

    /* Quick mode: tap second mode button (y = h*0.45f + bh + 20 + bh/2 + 6). */
    float by2 = screen_h * 0.45f + 70.0f + 20 + 70.0f / 2.0f + 6;
    app_touch(bx + bw / 2.0f, by2, 0, 1);
    app_touch(bx + bw / 2.0f, by2, 1, 1);
    assert(game_mode == MODE_QUICK);
    assert(game_screen == SCR_WORLD);
    assert((int)game_dna == 200);

    puts("Plague Inc.-style game (lobby, world, symptoms, two modes): OK");
    return 0;
}
