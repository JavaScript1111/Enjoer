#!/usr/bin/env python3
"""Regression tests for the ordinary Solo opponent's decisions and fair stats."""
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main

/* A repeatable sparring exercise: stationary ordinary player repeatedly
 * punches in one direction, while the bot must move around the active lane.
 * Large HP bars let us count attacks over 15 seconds without ending early;
 * no attack, defense, movement or cooldown values are changed. */
static void sparring(int seed) {
    srand(seed); screen_w = 1280; screen_h = 720; state_create();
    game_state = ST_SOLO; player_class = CLASS_ORDINARY; player_level = 0;
    reset_battle(); enemy_class = CLASS_ORDINARY; enemy_level = 0;
    battle_intro_reset();
    player->x = 600; player->y = 400; player->angle = 0;
    enemy->x = 760; enemy->y = 400; enemy->angle = pi;
    player->hp = player->max_hp = 200;
    enemy->hp = enemy->max_hp = 200;
    enemy_quick_dash_cd = 999; enemy_super_cd = 999; enemy_xmas_cd = 999;
    player_scale = 1; enemy_scale = 1; joy.dx = joy.dy = 0; dt = 0.02;
    int hits = 0;
    double previous_hp = player->hp;
    for (int i = 0; i < 750 && !finished; i++) {
        if (punch_cd <= 0 && punch_left <= 0) start_punch_now();
        update_game();
        if (player->hp < previous_hp - 0.01) hits++;
        previous_hp = player->hp;
    }
    assert(hits >= 5); /* Previously the bot landed no hits in 30 seconds. */
    state_destroy();
}

int main(void) {
    screen_w = 1280; screen_h = 720;
    state_create();
    test_solo_enemy_attack();
    test_enemy_tactical_ai();
    state_destroy(); state_create();
    assert(fabs(bot_speed - 190) < 1e-9);
    assert(fabs(bot_dodge_speed - 305) < 1e-9);
    assert(fabs(enemy_cooldown_min - 0.42) < 1e-9 && fabs(enemy_cooldown_max - 0.62) < 1e-9);
    assert(fabs(enemy_punch_reach - 82) < 1e-9 && fabs(enemy_punch_width - 82) < 1e-9);
    assert(fabs(enemy_base_hp - 20) < 1e-9 && fabs(punch_damage - 1.5) < 1e-9);
    assert(fabs(enemy_class_punch_damage_for(CLASS_ORDINARY, 0) - 1.575) < 1e-9);
    state_destroy();
    for (int seed = 1; seed <= 3; seed++) sparring(seed);
    puts("Ordinary Solo AI: attack, fair reaction and repeated-punch sparring OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-ordinary-ai-') as tmp:
    source = Path(tmp) / 'test.c'
    binary = Path(tmp) / 'test'
    source.write_text(harness)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-ffunction-sections', '-fdata-sections',
                    '-I', str(ROOT / 'src'), '-I', str(ROOT), '-I', str(ROOT / 'tools/host_test/stub'),
                    str(source), '-Wl,--gc-sections', '-lm', '-o', str(binary)], cwd=ROOT, check=True)
    subprocess.run([str(binary)], cwd=ROOT, check=True)
