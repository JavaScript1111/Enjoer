#!/usr/bin/env python3
"""Online chat close and battle back remain distinct and visually consistent."""
import os, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
source=r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w=1280; screen_h=720; state_create();
    game_state=ST_ONLINE; reset_battle(); battle_intro_t=0; finished=0;
    warn_open=docs_open=acct_open=studio_open=packs_open=0;
    t_dir=0; t_target=0; chat_set_open(1); ui_act_reset(); press_points_clear(); press_pulses_clear();
    double x=chat_close_x()+btn_w/2, y=chat_top_y()+btn_h/2;
    logic_touch(x,y,0,77); draw_online();
    assert(chat_open==1 && t_dir==0);
    logic_touch(x,y,1,77);
    assert(chat_open==0 && t_dir==0 && game_state==ST_ONLINE);
    chat_set_open(1); assert(logic_back()==1 && chat_open==0 && t_dir==0);
    chat_set_open(1); finished=1; finish_t=alert_hold;
    logic_touch(x,y,0,79); logic_touch(x,y,1,79);
    assert(chat_open==0 && t_dir==0); finished=0;
    press_points_clear(); press_pulses_clear(); ui_act_reset();
    logic_touch(x,y,0,78); draw_battle_back();
    assert((stub_gradient_color & 0xffffffu)==((uint32_t)blend_color(ui_purple,RGB(255,255,255),0.05)&0xffffffu));
    assert(press_button_scale(battle_back_x(),battle_back_y(),btn_w,btn_h)>1);
    logic_touch(x,y,1,78); assert(t_dir==1);
    t_dir=0; game_state=ST_ROOMS; rooms_waiting=1; language=0; adm_reset_log(); draw_rooms();
    assert(adm_has_text("Loading...")); rooms_waiting=0;
    state_destroy(); puts("online chat close, battle back and room loading OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-chat-') as temp:
    c=Path(temp)/'test.c'; b=Path(temp)/'test'; c.write_text(source)
    subprocess.run([os.environ.get('CC','cc'),'-std=c99','-ffunction-sections','-fdata-sections',
        '-I',str(ROOT/'src'),'-I',str(ROOT),'-I',str(ROOT/'tools/host_test/stub'),str(c),
        '-Wl,--gc-sections','-lm','-o',str(b)],cwd=ROOT,check=True)
    subprocess.run([str(b)],cwd=ROOT,check=True)
