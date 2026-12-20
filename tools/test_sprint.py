#!/usr/bin/env python3
"""Held sprint, stamina, multitouch and class ability regression."""
import os, subprocess, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w=1280; screen_h=720; state_create();
    for (int mode=0; mode<3; ++mode) {
        game_state = mode==0 ? ST_SOLO : mode==1 ? ST_ONLINE : ST_BOSS;
        player_class=CLASS_ORDINARY; reset_battle(); battle_intro_t=0; online_ready=1;
        player->hp=100; dt=0.1; language=0;
        stub_gradient_n=0; adm_reset_log(); text_watch("Stamina"); draw_controls();
        assert(stub_gradient_n > 0 && (stub_gradient_colors[0] & 0xFFFFFFu) == 0x56C8F0u);
        assert(fabs(stub_gradient_xs[0] - ((screen_w - 460) * 0.5 + 2)) < 0.01);
        assert(adm_has_text("Stamina 100/100") && stub_watch_hit);
        double h = clamp(screen_h * 0.055, 30, 40), y = screen_h - h - 12;
        double ink_center = stub_watch_y + text_ink_top("Stamina 100/100") * 0.62 +
                            text_ink_height("Stamina 100/100") * 0.62 / 2;
        assert(fabs(ink_center - (y + h/2 - 1.5)) < 0.1);
        double x=ui_battle_control_x(blk_x);
        touch_game(x,blk_y,0,101); assert(sprint_id==101 && quick_dash_t==0);
        joy.dx=1; joy.dy=0;
        assert(fabs(player_walk_speed() - joy_speed*CUBE_SPEED_MULT*0.7)<1e-6);
        tick_sprint();
        assert(sprint_active==1 && fabs(sprint_stamina-97.5)<1e-7);
        assert(fabs(player_walk_speed() - joy_speed*CUBE_SPEED_MULT*1.5*0.95)<1e-6);
        touch_game(x,blk_y,0,102); touch_game(x,blk_y,1,102);
        assert(sprint_id==101);
        for(int i=0;i<39;i++) tick_sprint();
        assert(sprint_stamina==0 && sprint_exhausted==1);
        tick_sprint(); assert(sprint_active==0 && sprint_stamina==0);
        touch_game(0,0,1,101); tick_sprint();
        assert(sprint_id==-1 && sprint_active==0 && fabs(sprint_stamina-2)<1e-7);
        for(int i=0;i<49;i++) tick_sprint(); assert(sprint_stamina==100);
        touch_game(x,blk_y,0,103); logic_touch(0,0,3,103);
        assert(sprint_id==-1 && sprint_active==0);
        quick_dash_cd=0; quick_dash_t=0; fire_quick_dash(); assert(quick_dash_t>0);
    }
    player_class=CLASS_CODECRACKER; reset_battle(); player->hp=100; dt=0.1;
    joy.dx=1; joy.dy=0; sprint_id=99; codecracker_super_t=2; sprint_stamina=100;
    tick_sprint(); assert(sprint_active==0 && sprint_stamina==100);
    codecracker_super_t=0; tick_sprint(); assert(sprint_active==1 && sprint_stamina<100);
    state_destroy(); puts("Sprint hold, exhaustion, recovery, multitouch and class dash OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-sprint-') as tmp:
    source, binary = Path(tmp)/'test.c', Path(tmp)/'test'
    source.write_text(harness)
    subprocess.run([os.environ.get('CC','cc'),'-std=c99','-ffunction-sections','-fdata-sections',
        '-I',str(ROOT/'src'),'-I',str(ROOT),'-I',str(ROOT/'tools/host_test/stub'),str(source),
        '-Wl,--gc-sections','-lm','-o',str(binary)],cwd=ROOT,check=True)
    subprocess.run([str(binary)],cwd=ROOT,check=True)
