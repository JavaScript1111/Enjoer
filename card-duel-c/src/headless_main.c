/*
 * Card Duel - headless runner: plays a full auto game against the AI
 * and writes a PPM snapshot. No window.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "duel.h"

static uint32_t g_fb[1280 * 720];

static int write_ppm(const char *path, const uint32_t *fb, int w, int h) {
    FILE *f = fopen(path, "wb");
    int x, y;
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t p = fb[y * w + x];
            fputc((int)((p >> 16) & 0xFFu), f);
            fputc((int)((p >> 8) & 0xFFu), f);
            fputc((int)(p & 0xFFu), f);
        }
    }
    fclose(f);
    return 1;
}

static void click_center(Duel *d, int x, int y, int w, int h) {
    duel_mouse_down(d, x + w / 2, y + h / 2);
}

int main(int argc, char **argv) {
    Duel d;
    const char *path = argc > 1 ? argv[1] : "/tmp/cardduel.ppm";
    int frames = 0;
    int x, y, w, h, i;

    memset(&d, 0, sizeof(d));
    duel_init(&d, g_fb, 1280, 720);

    /* Start the duel from the menu. */
    duel_start_rect(&d, &x, &y, &w, &h);
    click_center(&d, x, y, w, h);

    /* Autoplay: greedy first-affordable-card player vs the dragon AI. */
    while (duel_phase(&d) != DUEL_OVER && frames < 60000) {
        duel_frame(&d, 1.0f / 60.0f);
        (void)duel_take_sfx(&d);
        if (duel_phase(&d) == DUEL_PLAYER) {
            int played = 0;
            for (i = 0; i < duel_hand_count(&d); i++) {
                if (duel_card_cost(&d, i) <= duel_player_mana(&d)) {
                    duel_card_rect(&d, i, &x, &y, &w, &h);
                    click_center(&d, x, y, w, h);
                    played = 1;
                    break;
                }
            }
            if (!played) {
                duel_end_turn_rect(&d, &x, &y, &w, &h);
                click_center(&d, x, y, w, h);
            }
        }
        frames++;
    }
    {
        int finished = duel_phase(&d) == DUEL_OVER;
        printf("autoplay finished=%d frames=%d turns=%d played=%d dealt=%d winner=%d\n",
               finished, frames, d.turn, d.stats_played, d.stats_dealt, d.winner);
        if (!finished) {
            printf("selftest=FAIL game did not end\n");
            return 2;
        }
    }

    /* Fresh board for the snapshot: started duel, a second in. */
    duel_init(&d, g_fb, 1280, 720);
    duel_start_rect(&d, &x, &y, &w, &h);
    click_center(&d, x, y, w, h);
    for (i = 0; i < 90; i++) duel_frame(&d, 1.0f / 60.0f);
    /* Play the first affordable card and catch the flight mid-air. */
    for (i = 0; i < duel_hand_count(&d); i++) {
        if (duel_card_cost(&d, i) <= duel_player_mana(&d)) {
            duel_card_rect(&d, i, &x, &y, &w, &h);
            click_center(&d, x, y, w, h);
            break;
        }
    }
    for (i = 0; i < 15; i++) duel_frame(&d, 1.0f / 60.0f);
    duel_render(&d);

    if (!write_ppm(path, g_fb, 1280, 720)) {
        printf("shot=FAILED cannot write %s\n", path);
        return 1;
    }
    printf("shot=%s selftest=PASS\n", path);
    return 0;
}
