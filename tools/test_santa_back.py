#!/usr/bin/env python3
"""Santa's spinning Back travels farther, hits once and is vulnerable."""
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
    player_class = CLASS_SANTA; game_state = ST_SOLO; reset_battle();
    player->x = 500; player->y = 300; player->angle = 0;
    player->max_hp = 100; player->hp = 100;
    enemy->x = 400; enemy->y = 300; enemy->hp = 100; enemy->size = 25;
    finished = 0; dt = 0.02; super2_cd = 0; quick_dash_t = 0;
    fire_super2();
    assert(santa_back_active == 1 && quick_dash_t > quick_dash_time);
    take_damage(2); assert(fabs(player->hp - 97.8) < 1e-6);
    for (int i = 0; i < 20 && quick_dash_t > 0; i++) { move_player(); tick_quick_dash(); }
    assert(player->x < 500 - quick_dash_speed * quick_dash_time);
    assert(santa_back_hit == 1 && enemy->hp < 100);
    double health = enemy->hp;
    move_player(); assert(enemy->hp == health);
    take_damage(2); assert(fabs(player->hp - 95.8) < 1e-6);
    /* The same swept collision on the receiving online client hits only once. */
    game_state = ST_ONLINE; player_class = CLASS_ORDINARY; player->hp = 100;
    player->x = 500; player->y = 300; revive_prot = 0; finished = 0;
    arr_set(remotes, remote_fields + 10, CLASS_SANTA);
    remote_dash_set(1, DASH_X, 620); remote_dash_set(1, DASH_Y, 300);
    stub_rx[1] = 480 / battle_world_w(); stub_ry[1] = 300 / battle_world_h();
    remote_dash_set(1, DASH_HIT_DONE, 0);
    remote_dash_apply_hit(1, 140);
    assert(player->hp < 100 && remote_dash_get(1, DASH_HIT_DONE) == 1);
    state_destroy(); puts("Santa Back: longer dash, single hit, vulnerability and online collision OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-santa-") as tmp:
    src, exe = Path(tmp)/"test.c", Path(tmp)/"test"
    src.write_text(harness)
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-ffunction-sections", "-fdata-sections",
                    "-I", str(ROOT / "src"), "-I", str(ROOT), "-I", str(ROOT / "tools/host_test/stub"),
                    str(src), "-Wl,--gc-sections", "-lm", "-o", str(exe)], cwd=ROOT, check=True)
    subprocess.run([str(exe)], cwd=ROOT, check=True)
