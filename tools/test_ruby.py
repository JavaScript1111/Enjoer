#!/usr/bin/env python3
"""Focused access, stone, self-damage and push regression tests."""
import json
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
rules = json.loads((ROOT / 'firebase.rules.json').read_text())['rules']
r = rules['rooms']['$room']['players']['$slot']['cls']['.validate']
assert 'newData.val() <= 7' in r
assert 'newData.val() <= 3' in rules['rooms']['$room']['players']['$slot']['skin']['.validate']
assert '\\"punch\\":%.1f' in (ROOT / 'src/engine/network/room_sync.inc').read_text()
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    state_create();
    stub_login_status = 2; stub_local_profile = 0;
    snprintf(stub_login_nick, sizeof(stub_login_nick), "qwertyuiopaj1234");
    assert(!ruby_allowed() && !class_visible(CLASS_RUBY));
    pick_class(CLASS_RUBY); assert(player_class != CLASS_RUBY);
    snprintf(stub_login_nick, sizeof(stub_login_nick), "Dimasi4ek229");
    assert(ruby_allowed() && class_visible(CLASS_RUBY));
    stub_local_profile = 1; assert(!ruby_allowed()); stub_local_profile = 0;
    pick_class(CLASS_RUBY); assert(player_class == CLASS_RUBY);
    game_state = ST_SOLO;
    reset_battle();
    player->max_hp = 100; player->hp = 50;
    fire_super(); assert(ruby_stone_t == 4 && player->hp == 60);
    assert(player_walk_speed() < joy_speed * CUBE_SPEED_MULT * 0.2);
    take_damage(20); assert(player->hp == 60);
    fire_quick_dash(); assert(quick_dash_t == 0);
    dt = 1; tick_second_super(); assert(fabs(player->hp - 59) < 1e-6 && ruby_stone_t == 3);
    tick_second_super(); tick_second_super(); tick_second_super();
    assert(ruby_stone_t == 0 && fabs(player->hp - 56) < 1e-6);
    take_damage(2); assert(player->hp < 56);
    player->hp = 50; player->x = 100; player->y = 100;
    enemy->x = 110; enemy->y = 100; enemy->hp = 100;
    fire_super2(); assert(fabs(player->hp - 42) < 1e-6 && punch_enemy_push_left > 0);
    reset_second_super(); player->hp = 0.5; dt = 1; tick_second_super();
    assert(player->hp == 0);
    /* Ruby uses an existing, invalid class/skin pair on the wire, so the
     * current database rules need no deployment. Decode only for the owner. */
    stub_net_slot = 0; stub_online[1] = 1; stub_ralive[1] = 1;
    stub_class[1] = CLASS_ORDINARY; stub_rskin[1] = 3;
    snprintf(stub_nicks[1], sizeof(stub_nicks[1]), "someone_else");
    read_remotes(); assert(arr_get(remotes, remote_fields + 10) == CLASS_ORDINARY);
    arr_set(remotes, remote_fields, 0);
    snprintf(stub_nicks[1], sizeof(stub_nicks[1]), "Dimasi4ek229");
    read_remotes(); assert(arr_get(remotes, remote_fields + 10) == CLASS_RUBY);
    stub_rpunch[1] = 1.5; start_remote_punch(1);
    assert(arr_get(remote_punches, punch_fields + 6) == 1);
    player_class = CLASS_ORDINARY; game_state = ST_ONLINE; finished = 0;
    death_reset(); player->max_hp = 100; player->hp = 100;
    player->x = battle_world_w() * 0.5; player->y = battle_world_h() * 0.5;
    stub_rx[1] = (player->x - 20) / battle_world_w(); stub_ry[1] = player->y / battle_world_h();
    arr_set(remotes, remote_fields + 1, player->x - 20); arr_set(remotes, remote_fields + 2, player->y);
    arr_set(remotes, remote_fields + 5, 1); start_remote_punch(1);
    update_remote_punches();
    assert(player->hp == 100 && punch_player_push_left > 0);
    snprintf(stub_nicks[1], sizeof(stub_nicks[1]), "someone_else");
    start_remote_punch(1); assert(arr_get(remote_punches, punch_fields + 6) == 0);
    state_destroy(); puts("Ruby access, stone, drain, lethal damage, push and online identity OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-ruby-') as tmp:
    source, binary = Path(tmp) / 'test.c', Path(tmp) / 'test'
    source.write_text(harness)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-ffunction-sections', '-fdata-sections',
                    '-I', str(ROOT / 'src'), '-I', str(ROOT), '-I', str(ROOT / 'tools/host_test/stub'),
                    str(source), '-Wl,--gc-sections', '-lm', '-o', str(binary)], cwd=ROOT, check=True)
    subprocess.run([str(binary)], cwd=ROOT, check=True)
