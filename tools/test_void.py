#!/usr/bin/env python3
"""Void purchase, look, custom sound and role-aware finisher."""
import os
import subprocess
import tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w = 1280; screen_h = 720; state_create();
    set_class_owned(CLASS_IZUM, 1); player_class = CLASS_IZUM;
    void_skin_owned = void_skin_selected = 0; stub_void_owned = stub_void_selected = 0;
    assert(class_has_skins(CLASS_IZUM) && skin_count_for(CLASS_IZUM) == 2);
    assert(strcmp(skin_name_for(CLASS_IZUM, SKIN_SPECIAL), "Void") == 0);
    cups = 499; pick_skin(1); assert(cups == 499 && void_skin_owned == 0);
    cups = 500; pick_skin(1);
    assert(cups == 0 && void_skin_owned == 1 && void_skin_selected == 1);
    assert(stub_void_owned == 1 && stub_void_selected == 1);
    assert(current_skin() == SKIN_SPECIAL && class_look(CLASS_IZUM, SKIN_SPECIAL) == LOOK_VOID);
    punch_snd(); assert(strcmp(stub_last_snd, "void_punch.wav") == 0);
    finished = 0; player_stun = 0; izum_reroll_cd = 0;
    izum_reroll_first_ability(); assert(strcmp(stub_last_snd, "void_reroll.wav") == 0);
    izum_start_back_dash(); assert(strcmp(stub_last_snd, "back_dash.wav") == 0);
    quick_dash_t = 0;
    /* Particles render over the body, from its centre to outside its edge,
     * using only grey shades and moving without gameplay RNG. */
    adm_circle_n = 0; dt = 0.016;
    draw_fighter_body_stretched(500, 350, 0, LOOK_VOID, 0, 1, 0);
    assert(adm_circle_n == 360);
    double half = fighter_sprite_half(player_scale);
    int inside = 0, outside = 0, near_centre = 0;
    for (int i = 0; i < adm_circle_n; i++) {
        unsigned c = adm_circle_colors[i];
        unsigned r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
        double distance = hypot(adm_circle_xs[i] - 500, adm_circle_ys[i] - 350);
        assert(r == 255 && g == 255 && b == 255 && (c >> 24) > 0);
        assert(distance <= half * 1.63);
        if (distance < half * 0.8) inside++;
        if (distance < half * 0.35) near_centre++;
        if (distance > half * 1.05) outside++;
    }
    assert(inside > 0 && outside > 0 && near_centre > 0);
    /* Every core has a larger, translucent white halo at the same location. */
    for (int i = 0; i < 360; i += 2) {
        assert(adm_circle_xs[i] == adm_circle_xs[i + 1] && adm_circle_ys[i] == adm_circle_ys[i + 1]);
        assert(fabs(adm_circle_rs[i] / adm_circle_rs[i + 1] - 3.5) < 1e-5);
        assert((adm_circle_colors[i] >> 24) < (adm_circle_colors[i + 1] >> 24));
    }
    double particle_x = adm_circle_xs[0], particle_y = adm_circle_ys[0];
    adm_circle_n = 0; dt = 0.05; tick_visual_animation_clock();
    draw_fighter_body_stretched(500, 350, 0, LOOK_VOID, 0, 1, 0);
    assert(adm_circle_n == 360 && hypot(adm_circle_xs[0] - particle_x, adm_circle_ys[0] - particle_y) > 0.1);
    /* Drawing another Void in the same frame must not speed either orbit. */
    particle_x = adm_circle_xs[0]; particle_y = adm_circle_ys[0];
    adm_circle_n = 0; draw_fighter_body_stretched(500, 350, 0, LOOK_VOID, 0, 1, 0);
    assert(fabs(adm_circle_xs[0] - particle_x) < 1e-6 && fabs(adm_circle_ys[0] - particle_y) < 1e-6);
    double phase_start = void_phase; dt = 1.0 / 30;
    for (int i = 0; i < 30; i++) tick_visual_animation_clock();
    double elapsed30 = void_phase - phase_start;
    void_phase = phase_start; dt = 1.0 / 60;
    for (int i = 0; i < 60; i++) tick_visual_animation_clock();
    assert(fabs(void_phase - phase_start - elapsed30) < 1e-8);
    adm_circle_n = 0; draw_fighter_body_stretched(500, 350, 0, LOOK_VOID, 0, 0, 0);
    assert(adm_circle_n == 0); /* no opaque particles during full fade */
    pick_skin(0); assert(current_skin() == SKIN_NORMAL && stub_void_selected == 0);
    punch_snd(); assert(strcmp(stub_last_snd, "punch.wav") == 0);
    izum_reroll_cd = 0; izum_reroll_first_ability();
    assert(strcmp(stub_last_snd, "reroll.wav") == 0);
    pick_skin(1); assert(cups == 0 && current_skin() == SKIN_SPECIAL);
    /* Void crosses the target, then stands still while the victim fades.
     * No other class receives this finisher. */
    game_state = ST_SOLO; reset_battle(); finished = 0;
    player->x = 400; player->y = 300; player->angle = 0;
    enemy->x = 500; enemy->y = 300; enemy->angle = 0;
    death_begin_enemy(); assert(death_void_finisher == 1);
    death_phase = DEATH_PHASE_STRIKE; death_t = 0;
    double ax, ay, aa, bx, by, ba;
    death_killer_pose(&ax, &ay, &aa);
    death_t = DEATH_STRIKE_TIME; death_killer_pose(&bx, &by, &ba);
    assert(ax < death_vx && bx > death_vx);
    double end_x = bx, end_y = by;
    death_t = 0; dt = DEATH_STRIKE_TIME; death_update();
    assert(death_phase == DEATH_PHASE_COLLAPSE && death_killer_fade_of(FLOOK_ME) == 1);
    death_killer_pose(&bx, &by, &ba); assert(fabs(bx - end_x) < 1e-6 && fabs(by - end_y) < 1e-6);
    dt = DEATH_VICTIM_FADE_TIME; death_update();
    assert(death_fade_of(FLOOK_BOT) < 1 && death_killer_fade_of(FLOOK_ME) == 1);
    death_killer_pose(&bx, &by, &ba); assert(fabs(bx - end_x) < 1e-6 && fabs(by - end_y) < 1e-6);
    death_reset(); player_class = CLASS_ORDINARY; death_begin_enemy(); assert(death_void_finisher == 0);
    death_reset();
    /* Remote Izum uses the same class/skin-pair finisher. */
    death_killer = DEATH_KILLER_REMOTE; death_killer_index = 1;
    arr_set(remotes, remote_fields + 10, CLASS_IZUM); arr_set(remotes, remote_fields + 11, SKIN_SPECIAL);
    assert(death_killer_is_void() == 1);
    game_state = ST_ONLINE; finished = 0; player->x = 500; player->y = 300;
    arr_set(remotes, remote_fields + 1, 400); arr_set(remotes, remote_fields + 2, 300);
    arr_set(remotes, remote_fields + 3, 0); arr_set(remotes, remote_fields + 5, 1);
    death_begin(DEATH_ACTOR_PLAYER, DEATH_ROLE_VICTIM, DEATH_KILLER_REMOTE, -1, 1, 2);
    assert(death_void_finisher == 1);
    death_phase = DEATH_PHASE_STRIKE; death_t = 0; dt = DEATH_STRIKE_TIME; death_update();
    assert(death_phase == DEATH_PHASE_COLLAPSE && death_killer_fade_of(FLOOK_REMOTE + 1) == 1);
    dt = DEATH_VICTIM_FADE_TIME; death_update(); assert(death_fade_of(FLOOK_ME) < 1);
    death_reset(); death_killer = DEATH_KILLER_REMOTE; death_killer_index = 1;
    arr_set(remotes, remote_fields + 10, CLASS_AZUM); assert(death_killer_is_void() == 0);
    state_destroy(); puts("Void: 500-cup purchase, selection, custom punch and finisher OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-void-") as tmp:
    src, exe = Path(tmp)/"test.c", Path(tmp)/"test"
    src.write_text(harness)
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-ffunction-sections", "-fdata-sections",
                    "-I", str(ROOT / "src"), "-I", str(ROOT), "-I", str(ROOT / "tools/host_test/stub"),
                    str(src), "-Wl,--gc-sections", "-lm", "-o", str(exe)], cwd=ROOT, check=True)
    subprocess.run([str(exe)], cwd=ROOT, check=True)
