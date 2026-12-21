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
    screen_w = 1280; screen_h = 720;
    state_create();
    death_killer = DEATH_KILLER_LOCAL; death_actor = DEATH_ACTOR_ENEMY;
    assert(fabs(death_strike_distance() -
           (death_killer_sprite_half() + death_victim_sprite_half() - DEATH_STRIKE_OVERLAP) * 1.10) < 1e-8);
    death_reset();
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
    /* The existing level screen opens upgrades in sequence, persists both
     * selected and unlocked levels, and each upgrade changes the stated skill. */
    set_class_progress(CLASS_RUBY, 0, 0);
    cups = 100000; level_action(CLASS_RUBY, 1);
    assert(class_level_of(CLASS_RUBY) == 1 && class_unlocked_of(CLASS_RUBY) == 1);
    level_action(CLASS_RUBY, 2); level_action(CLASS_RUBY, 3); level_action(CLASS_RUBY, 4);
    assert(player_level == 4 && stub_ruby_level == 4 && stub_ruby_unlocked == 4);
    select_level(CLASS_RUBY, 2);
    assert(player_level == 2 && stub_ruby_level == 2 && stub_ruby_unlocked == 4);
    player->max_hp = 100; player->hp = 50; ruby_drain_t = 999; dt = 1;
    fire_super(); assert(ruby_stone_t == 4 && super_cd == 12);
    for (int i = 0; i < 4; i++) tick_second_super();
    assert(fabs(player->hp - 66) < 1e-6);
    reset_second_super(); player->hp = 50; enemy->hp = 0;
    fire_super2(); assert(fabs(player->hp - 44) < 1e-6 && super2_cd == 5);
    select_level(CLASS_RUBY, 4); reset_second_super(); super_cd = 0; player->hp = 50;
    fire_super(); assert(super_cd == 10);
    fire_super2(); assert(super2_cd == 4);
    set_class_progress(CLASS_RUBY, 0, 0); sync_selected_class(); reset_battle();
    player->max_hp = 100; player->hp = 50;
    fire_super(); assert(ruby_stone_t == 4 && player->hp == 50);
    assert(player_walk_speed() < joy_speed * CUBE_SPEED_MULT * 0.2);
    take_damage(20); assert(player->hp == 50);
    fire_quick_dash(); assert(quick_dash_t == 0);
    dt = 1; tick_second_super(); assert(fabs(player->hp - 52.5) < 1e-6 && ruby_stone_t == 3);
    tick_second_super(); tick_second_super(); tick_second_super();
    assert(ruby_stone_t == 0 && fabs(player->hp - 60) < 1e-6);
    take_damage(2); assert(player->hp < 60);
    screen_w = 1280; screen_h = 720; dt = 0.02;
    player->hp = 50; player->x = 400; player->y = 300; player->angle = 0;
    enemy->x = 525; enemy->y = 300; enemy->hp = 100; enemy->size = 25;
    double enemy_start = enemy->x;
    fire_super2(); assert(fabs(player->hp - 42) < 1e-6 && punch_enemy_push_left > 0);
    assert(ruby_push_t > 0 && show_hitboxes == 1);
    adm_last_circle_r = 0; draw_player_hitbox_layer();
    assert(fabs(adm_last_circle_r - RUBY_PUSH_RADIUS) < 1e-6 &&
           fabs(adm_last_circle_x - player->x) < 1e-6 && fabs(adm_last_circle_y - player->y) < 1e-6);
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(enemy->x > enemy_start + 145 && fabs(enemy->hp - 99.5) < 1e-8);
    reset_second_super(); player->hp = 50; enemy->x = 300; enemy->y = 300;
    fire_super2(); assert(punch_enemy_push_left > 0); /* behind Ruby */
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(enemy->x < 200);
    reset_second_super(); player->hp = 50; enemy->x = 400; enemy->y = 500;
    fire_super2(); assert(punch_enemy_push_left == 0); /* outside the circle */
    reset_second_super(); player->hp = 50; enemy->x = 525; enemy->y = 300;
    ice_reset(); ice_blocks[0].on = 1; ice_blocks[0].x = 465;
    ice_blocks[0].y = 300; ice_blocks[0].r = 15;
    fire_super2(); assert(punch_enemy_push_left == 0); /* blocked by ice */
    ice_reset();
    /* Push redirects nearby projectiles without changing their speed or age. */
    reset_second_super(); player->hp = 50; player->x = 400; player->y = 300;
    enemy_ball.active = 1; enemy_ball.x = 500; enemy_ball.y = 300;
    enemy_ball.vx = -620; enemy_ball.vy = 0; enemy_ball.t = 2; enemy_ball.bounces = 3;
    enemy_xmas_balls[0].active = 1; enemy_xmas_balls[0].x = 400; enemy_xmas_balls[0].y = 400;
    enemy_xmas_balls[0].vx = 0; enemy_xmas_balls[0].vy = -620;
    enemy_xmas_balls[1].active = 1; enemy_xmas_balls[1].x = 900; enemy_xmas_balls[1].y = 300;
    enemy_xmas_balls[1].vx = -620; enemy_xmas_balls[1].vy = 0;
    enemy_gift->active = 1; enemy_gift->x = 300; enemy_gift->y = 300;
    enemy_gift->dx = 1; enemy_gift->dy = 0; enemy_gift->t = 0.2; enemy_gift->shot = 2;
    fire_super2();
    assert(enemy_ball.vx == 620 && enemy_ball.t == 2 && enemy_ball.bounces == 3);
    assert(enemy_xmas_balls[0].vy == 620 && enemy_xmas_balls[1].vx == -620);
    assert(enemy_gift->dx == -1 && enemy_gift->t == 0.2);
    double snow_x, snow_y;
    snow_step_pos(enemy_gift->x0, enemy_gift->y0, enemy_gift->dx, enemy_gift->dy,
                  enemy_gift->t, enemy_gift->shot, &snow_x, &snow_y);
    assert(fabs(snow_x - enemy_gift->x) < 1e-8 && fabs(snow_y - enemy_gift->y) < 1e-8);
    enemy_ball.active = 0; enemy_gift->active = 0;
    enemy_xmas_balls[0].active = enemy_xmas_balls[1].active = 0;
    reset_second_super(); game_state = ST_BOSS; player->hp = 50;
    enemy->x = 525; enemy->y = 300; enemy->hp = 100;
    boss_proj_life[0] = 3; boss_proj_x[0] = 500; boss_proj_y[0] = 300;
    boss_proj_vx[0] = -200; boss_proj_vy[0] = 0; boss_proj_ball[0] = 0;
    fire_super2(); assert(punch_enemy_push_left > 0);
    assert(boss_proj_vx[0] == 200 && boss_proj_life[0] == 3);
    boss_proj_life[0] = 0;
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(enemy->x > 670 && fabs(enemy->hp - 99.5) < 1e-8);
    game_state = ST_SOLO;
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
    stub_rx[1] = (player->x - 125) / battle_world_w(); stub_ry[1] = player->y / battle_world_h();
    arr_set(remotes, remote_fields + 1, player->x - 125); arr_set(remotes, remote_fields + 2, player->y);
    arr_set(remotes, remote_fields + 5, 1); start_remote_punch(1);
    update_remote_punches();
    assert(fabs(player->hp - 99.5) < 1e-8 && punch_player_push_left > 0);
    double player_start = player->x;
    dt = 0.02;
    for (int i = 0; i < 12; i++) tick_punch_knockback();
    assert(player->x > player_start + 145 && fabs(player->hp - 99.5) < 1e-8);
    update_remote_punches(); assert(fabs(player->hp - 99.5) < 1e-8); /* only once */
    /* Remote Ruby faces right, but a target behind must be pushed left. */
    punch_knockback_reset();
    stub_rx[1] = (player->x + 100) / battle_world_w(); stub_ry[1] = player->y / battle_world_h();
    arr_set(remotes, remote_fields + 1, player->x + 100);
    arr_set(remotes, remote_fields + 2, player->y);
    start_remote_punch(1); update_remote_punches();
    assert(punch_player_push_left > 0 && punch_player_push_dx < 0);
    punch_knockback_reset();
    stub_rx[1] = (player->x + 250) / battle_world_w();
    arr_set(remotes, remote_fields + 1, player->x + 250);
    start_remote_punch(1); update_remote_punches();
    assert(punch_player_push_left == 0 && arr_get(remote_punches, punch_fields) == 2);
    /* The push triggers Astra's parry but cannot damage or push through it. */
    player_class = CLASS_ASTRA; astra_parry_t = ASTRA_PARRY_TIME;
    player->hp = 100; revive_prot = 0; punch_knockback_reset();
    arr_set(remotes, remote_fields + 1, player->x - 100);
    arr_set(remotes, remote_fields + 2, player->y);
    start_remote_punch(1); update_remote_punches();
    assert(player->hp == 100 && punch_player_push_left == 0);
    astra_parry_t = 0; player_class = CLASS_RUBY; ruby_stone_t = 2;
    start_remote_punch(1); update_remote_punches();
    assert(player->hp == 100 && punch_player_push_left == 0);
    ruby_stone_t = 0;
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
