#!/usr/bin/env python3
"""Finger ownership, spring and clipped highlight on menu buttons."""
import os
from pathlib import Path
import subprocess
import tempfile
ROOT = Path(__file__).resolve().parents[1]
GAME = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w = 1280; screen_h = 720; state_create(); game_state = ST_LOBBY;
    warn_open = docs_open = acct_open = 0; press_overlay = 0; t_dir = 0;
    ui_button_phase = 0; dt = 1.0 / 60;
    press_points_clear(); press_pulses_clear();
    double x = 200, y = 100, w = 300, h = 60;
    press_points_move(250, 130, 7); button("test", x, y, w, h);
    assert(stub_glow_n == 0 && press_phase[0] == 0); /* no drag-over */
    press_points_add(250, 130, 7); button("test", x, y, w, h);
    assert(press_held[0] == 1 && stub_glow_n == 1 && press_button_scale(x,y,w,h) > 1);
    double before = stub_glow_x;
    press_points_move(350, 130, 7); button("test", x, y, w, h);
    assert(stub_glow_n == 2 && stub_glow_x > before + 90 && fabs(stub_glow_x - 350) < 0.001);
    press_points_move(505, 130, 7); button("test", x, y, w, h);
    assert(stub_glow_n == 3 && fabs(stub_glow_x - 505) < 0.001); /* just outside */
    press_points_move(350, 130, 7);
    for (int i = 0; i < 20; i++) update_button_press();
    assert(press_button_scale(x,y,w,h) > 1.045 && press_button_scale(x,y,w,h) < 1.055);
    button("test", x, y, w, h);
    assert((stub_gradient_color & 0xFFFFFFu) == ((uint32_t)blend_color(ui_purple, RGB(255,255,255), 0.05) & 0xFFFFFFu));
    press_points_drop(7);
    int count = stub_glow_n; button("test", x, y, w, h); assert(stub_glow_n == count);
    int bounced = 0;
    for (int i = 0; i < 60; i++) { update_button_press(); if (press_button_scale(x,y,w,h) < 0.999) bounced = 1; }
    assert(bounced && press_button_scale(x,y,w,h) == 1);
    press_points_add(250, 130, 8); button("test", x, y, w, h);
    press_points_clear(); button("test", x, y, w, h); assert(press_held[0] == 0);
    press_pulses_clear(); press_points_add(250, 130, 10); button("test", x, y, w, h);
    press_points_add(250, 230, 11); button("other", x, y+100, w, h);
    assert(press_held[0] == 1 && press_held[1] == 1);
    press_points_move(330, 230, 11);
    assert(press_hold_x[0] == 250 && press_hold_x[1] == 330);
    press_points_drop(10); assert(press_held[0] == 0 && press_held[1] == 1);
    /* Exercise the real frame cleanup and input path, not just draw_button. */
    press_points_clear(); press_pulses_clear(); ui_act_reset();
    packs_open = packs_fs_open = studio_open = acct_open = docs_open = warn_open = 0;
    new_theme = 0; cube_npc_dialogue_active = 0; t_dir = 0; t_fade = 0;
    double lx = menu_x(), ly = menu_row(0), lw = menu_btn_w(), lh = btn_h;
    logic_touch(lx + lw * 0.5, ly + lh * 0.5, 0, 43);
    logic_draw();
    int slot = press_button_slot(lx, ly, lw, lh);
    assert(slot >= 0 && press_held[slot] == 1);
    for (int i = 0; i < 30; i++) { update_button_press(); logic_draw(); }
    assert(press_held[slot] == 1 && press_button_scale(lx,ly,lw,lh) > 1.045);
    int glows = stub_glow_n;
    logic_touch(lx + lw * 0.65, ly + lh * 0.5, 2, 43); logic_draw();
    assert(stub_glow_n > glows && fabs(stub_glow_x - (lx + lw * 0.65)) < 0.01);
    logic_touch(lx + lw * 0.65, ly + lh * 0.5, 1, 43);
    assert(press_held[slot] == 0 && t_dir == 1 && t_target == ST_MODES);
    t_dir = 0; t_target = 0;
    for (int i = 0; i < 60; i++) { update_button_press(); logic_draw(); }
    assert(press_button_scale(lx,ly,lw,lh) == 1);
    logic_touch(lx + lw * 0.5, ly + lh * 0.5, 0, 44); logic_draw();
    slot = press_button_slot(lx,ly,lw,lh); assert(slot >= 0 && press_held[slot] == 1);
    logic_touch(0,0,3,-1); assert(press_held[slot] == 0);
    state_destroy(); puts("button: spring, multi-touch ownership, light tracking and release OK");
}
'''
CPP = r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
static int n; static float sx, weight;
static float X=20, Y=10, W=240, H=64, R=20;
static bool inside(float px,float py) {
    float cx=fmaxf(X+R,fminf(px,X+W-R)),cy=fmaxf(Y+R,fminf(py,Y+H-R));
    float dx=px-cx,dy=py-cy; return px>=X-0.001f&&px<=X+W+0.001f&&py>=Y-0.001f&&py<=Y+H+0.001f&&dx*dx+dy*dy<=R*R+0.1f;
}
extern "C" void rect(float x,float y,float w,float h,uint32_t c) {
    assert(inside(x,y)&&inside(x+w,y)&&inside(x,y+h)&&inside(x+w,y+h));
    float a=float(c>>24); assert(a>0); sx+=(x+w/2)*a; weight+=a; n++;
}
extern "C" void cb_button_glow(float,float,float,float,float,float,float,float);
int main(){
    cb_button_glow(X,Y,W,H,R,40,20,1); assert(n>0 && weight>0); float left=sx/weight;
    n=0;sx=weight=0; cb_button_glow(X,Y,W,H,R,220,55,1); assert(n>0 && sx/weight>left+100);
    n=0; cb_button_glow(X,Y,W,H,R,X+W+5,Y+H/2,1); assert(n>0); /* close outside */
    n=0; cb_button_glow(X,Y,W,H,R,X+W+200,Y+H/2,1); assert(n==0); /* too far */
    n=0;cb_button_glow(X,Y,W,H,R,100,40,0); assert(n==0);
    puts("button glow: clipped rounded corners and finger motion OK");
}
'''
with tempfile.TemporaryDirectory(prefix='cb4-button-') as tmp:
    p = Path(tmp); (p/'game.c').write_text(GAME); (p/'glow.cpp').write_text(CPP)
    subprocess.run([os.environ.get('CC','cc'),'-std=c99','-ffunction-sections','-fdata-sections',
                    '-I',str(ROOT),'-I',str(ROOT/'src'),'-I',str(ROOT/'tools/host_test/stub'),str(p/'game.c'),
                    '-Wl,--gc-sections','-lm','-o',str(p/'game')], check=True)
    subprocess.run([str(p/'game')],cwd=ROOT,check=True)
    subprocess.run([os.environ.get('CXX','c++'),'-std=c++11',str(p/'glow.cpp'),str(ROOT/'src/game/cpp/ui_fx.cpp'),
                    '-o',str(p/'glow')],check=True)
    subprocess.run([str(p/'glow')],check=True)
