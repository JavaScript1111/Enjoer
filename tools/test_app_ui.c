#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w=1080, screen_h=1920;
static double dt=.05;
static void roundrect(float x,float y,float w,float h,float r,uint32_t c) {(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;}
static void circle(float x,float y,float r,uint32_t c) {(void)x;(void)y;(void)r;(void)c;}
static void line(float x1,float y1,float x2,float y2,float th,uint32_t c) {(void)x1;(void)y1;(void)x2;(void)y2;(void)th;(void)c;}
static void text_scaled_color(const char *str,float x,float y,uint32_t c,float size) {assert(str);(void)x;(void)y;(void)c;(void)size;}
static int text_ink_width(const char *str) {return (int)strlen(str)*12;}
#include "game/app_ui.inc"
int main(void) {
    (void)app_back;
    app_reset();
    app_draw();
    assert(game_screen == SCR_MAP);
    assert(game_running == 1);
    assert(game_speed == SPEED_NORMAL);

    /* Distance between regions works. */
    float d = region_distance(REG_NORTH_AMERICA, REG_SOUTH_AMERICA);
    assert(d > 0);
    float d2 = region_distance(REG_EUROPE, REG_RUSSIA);
    assert(d2 > 0);

    /* Start in North America infected. */
    assert(game_region_infected[REG_NORTH_AMERICA] == 1);

    /* Simulate several days. */
    for (int i = 0; i < 400; i++) app_update();
    assert(game_day > 1);
    assert(game_dna > 0);

    /* Infection spreads from North America. */
    int any_other = 0;
    for (int i = 1; i < REG_REGIONS; i++) {
        if (game_region_infected[i]) { any_other = 1; break; }
    }
    assert(any_other);

    /* Time controls. */
    game_speed = SPEED_PAUSED;
    float cure_before = game_cure;
    for (int i = 0; i < 100; i++) app_update();
    assert(game_cure == cure_before); /* paused: no cure progress */
    game_speed = SPEED_NORMAL;

    /* Switch to disease screen and back via touch. */
    app_touch(120, 1845, 0, 1); app_touch(120, 1845, 1, 1);
    assert(game_screen == SCR_DISEASE);
    app_touch(110, 1830, 0, 1); app_touch(110, 1830, 1, 1);
    assert(game_screen == SCR_MAP);

    /* Game over via cure = 100. */
    game_cure = 100.0f;
    game_lost = 1;
    game_running = 0;
    game_screen = SCR_GAME_OVER;
    app_draw();

    /* Restart. */
    app_touch(540, 1422, 0, 1); app_touch(540, 1422, 1, 1);
    assert(game_screen == SCR_MAP);
    assert(game_running == 1);

    /* Landscape still works. */
    screen_w = 1920; screen_h = 1080;
    app_reset();
    assert(game_screen == SCR_MAP);
    app_draw();

    puts("Plague game (map, disease screen, time, distance, game over): OK");
    return 0;
}
