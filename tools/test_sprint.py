#!/usr/bin/env python3
"""Side dodges, no stamina bar, punch reach and lunge regression."""
import os, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
harness=r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w=1280; screen_h=720; state_create();
    assert(punch_reach==82 && punch_width==82);
    assert(enemy_punch_reach==82 && enemy_punch_width==82);
    assert(fabs(punch_lunge_distance-5.5)<1e-9);
    for (int mode=0;mode<3;mode++) {
        game_state = mode==0 ? ST_SOLO : mode==1 ? ST_ONLINE : ST_BOSS;
        player_class=CLASS_ORDINARY; reset_battle(); battle_intro_t=0; online_ready=1;
        finished=0; player->hp=player->max_hp=100; player->x=600; player->y=400;
        player->angle=0; dt=0.02; death_reset();
        adm_reset_log(); text_watch("Stamina"); draw_controls();
        assert(!stub_watch_hit && adm_has_text("<") && adm_has_text(">"));
        touch_game(joy.x,joy.y,0,100); assert(joy_id==100);
        touch_game(dodge_pad_x(-1),dodge_pad_y(),0,101);
        touch_game(dodge_pad_x(-1),dodge_pad_y(),1,101);
        assert(joy_id==100); /* a second finger never releases the joystick */
        assert(dodge_cd==2 && quick_dash_t==0.2 && dodge_invuln==0.2);
        adm_reset_log(); draw_controls();
        int twos=0; for (int j=0;j<adm_text_n;j++) if (!strcmp(adm_text[j],"2")) twos++;
        assert(twos==2); /* both pads show the same countdown */
        recording_show_native_controls(); assert(strstr(stub_recording_control_labels,"\n2\n"));
        assert(fabs(quick_dash_dx)<1e-6 && quick_dash_dy < -0.99);
        double hp=player->hp, x=player->x, y=player->y;
        take_damage_at(5, x+10,y); assert(player->hp==hp);
        move_player(); assert(player->y < y && fabs(player->x-x)<0.01);
        touch_game(dodge_pad_x(1),dodge_pad_y(),0,102);
        assert(quick_dash_dy < -0.99); /* cooldown forbids reversal */
        for(int i=0;i<110;i++) {
            if (quick_dash_t > 0) move_player();
            tick_quick_dash(); tick_revive();
            if (i==55) {
                adm_reset_log(); draw_controls();
                int ones=0; for (int j=0;j<adm_text_n;j++) if (!strcmp(adm_text[j],"1")) ones++;
                assert(ones==2);
            }
        }
        assert(y - player->y > 160 && y - player->y < azum_dash_speed * azum_dash_time);
        assert(dodge_cd==0 && dodge_invuln==0 && quick_dash_t==0);
        take_damage(1); assert(player->hp < hp); hp=player->hp;
        touch_game(dodge_pad_x(1),dodge_pad_y(),0,103);
        assert(quick_dash_dy>0.99 && dodge_cd>0);
        /* Existing class quick dash is separate and works once no dodge is active. */
        quick_dash_t=0; dodge_cd=0; dodge_invuln=0; revive_prot=0; quick_dash_cd=0;
        fire_quick_dash(); assert(quick_dash_t>0);
    }
    /* At common display sizes dodge controls do not overlap snowball or punch. */
    for (int w=540; w<=1280; w+=370) {
        screen_w=w; screen_h=720; reset_battle();
        assert(atk3_x < christmas_pad_x() && christmas_pad_x() < atk2_x);
        assert(christmas_pad_y()==atk2_y && atk2_y==atk3_y);
        assert(dist(christmas_pad_x(),christmas_pad_y(),atk2_x,atk2_y) > christmas_pad_r()+14+battle_super_pad_r());
        assert(dist(christmas_pad_x(),christmas_pad_y(),atk3_x,atk3_y) > christmas_pad_r()+14+battle_super_pad_r());
        assert(dodge_pad_x(-1)<dodge_pad_x(1) && dodge_pad_x(1)<atk_x);
        for (int side=-1;side<=1;side+=2) {
            assert(dist(dodge_pad_x(side),dodge_pad_y(),atk_x,atk_y) > dodge_pad_r()+battle_pad_r());
            assert(dist(dodge_pad_x(side),dodge_pad_y(),christmas_pad_x(),christmas_pad_y()) > dodge_pad_r()+christmas_pad_r());
        }
    }
    screen_w=1280; screen_h=720; game_state=ST_SOLO; reset_battle();
    battle_intro_t=0; stub_christmas=1; finished=0; christmas_reset();
    assert(christmas_pad_hit(atk2_x,atk2_y)==0 && christmas_pad_hit(atk3_x,atk3_y)==0);
    assert(christmas_pad_hit(christmas_pad_x(),christmas_pad_y())==1);
    touch_game(christmas_pad_x(),christmas_pad_y(),0,190);
    assert(xmas_cd > 0 && xmas_balls[0].active==1);
    stub_christmas=0;
    /* Online hit callbacks consume the shot but do not apply damage or recoil. */
    game_state=ST_ONLINE; player_class=CLASS_ORDINARY; reset_battle(); online_ready=1;
    battle_intro_t=0; finished=0; death_reset(); player->hp=player->max_hp=100;
    player->x=600; player->y=400; player->angle=0; dt=0.02;
    stub_net_slot=0; stub_online[1]=1; stub_ralive[1]=1; stub_class[1]=CLASS_ORDINARY;
    arr_set(remotes,remote_fields,1); arr_set(remotes,remote_fields+5,1);
    arr_set(remotes,remote_fields+10,CLASS_ORDINARY);
    arr_set(remotes,remote_fields+1,player->x-50); arr_set(remotes,remote_fields+2,player->y);
    arr_set(remotes,remote_fields+3,0); stub_rpunch[1]=1;
    fire_dodge(-1); start_remote_punch(1); update_remote_punches();
    assert(player->hp==100 && punch_player_push_left==0);
    /* Mirrored recording contains both controls. */
    recording_show_native_controls();
    assert(stub_recording_controls_count==40 && stub_recording_controls[13]>0 && stub_recording_controls[37]>0);
    assert(strstr(stub_recording_control_labels,"\n2\n"));
    dodge_cd=0; recording_show_native_controls();
    assert(strstr(stub_recording_control_labels,"<") && strstr(stub_recording_control_labels,">"));
    state_destroy(); puts("two dodges, invulnerability, cooldown, punch size and recording OK");
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-dodge-') as d:
    c=Path(d)/'test.c'; exe=Path(d)/'test'; c.write_text(harness)
    subprocess.run([os.environ.get('CC','cc'),'-std=c99','-ffunction-sections','-fdata-sections',
      '-I',str(ROOT),'-I',str(ROOT/'src'),'-I',str(ROOT/'tools/host_test/stub'),str(c),
      '-Wl,--gc-sections','-lm','-o',str(exe)],cwd=ROOT,check=True)
    subprocess.run([str(exe)],cwd=ROOT,check=True)
