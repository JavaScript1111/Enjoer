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
    press_points_add(250, 130, 99); press_points_move(650, 130, 99); button("test", x, y, w, h);
    assert(press_held[0] == 1 && press_button_scale(x,y,w,h) == 1 && stub_glow_n == 0);
    press_points_drop(99);
    press_points_add(250, 130, 7); button("test", x, y, w, h);
    assert(press_held[0] == 1 && press_glow[0] == 0);
    update_button_press(); button("test", x, y, w, h);
    assert(stub_glow_alpha > 0 && stub_glow_alpha < 1);
    assert(press_held[0] == 1 && stub_glow_n == 1 && press_button_scale(x,y,w,h) > 1);
    double before = stub_glow_x;
    press_points_move(350, 130, 7); button("test", x, y, w, h);
    assert(stub_glow_n == 2 && stub_glow_x > before + 90 && fabs(stub_glow_x - 350) < 0.001);
    press_points_move(505, 130, 7); button("test", x, y, w, h);
    assert(stub_glow_n == 3 && fabs(stub_glow_x - 505) < 0.001);
    assert(button_press_k(x,y,w,h) > 0); /* do not snap on leaving */
    for (int i=0; i<30; i++) update_button_press();
    assert(button_press_k(x,y,w,h) == 0 && fabs(press_button_scale(x,y,w,h)-1) < 0.001);
    press_points_move(700, 130, 7); button("test", x, y, w, h);
    assert(stub_glow_n == 3); /* no light when well beyond its radius */
    press_points_move(350, 130, 7); update_button_press(); button("test", x, y, w, h);
    assert(stub_glow_n == 4 && button_press_k(x,y,w,h) > 0); /* re-enter */
    for (int i = 0; i < 20; i++) update_button_press();
    assert(press_button_scale(x,y,w,h) > 1.045 && press_button_scale(x,y,w,h) < 1.055);
    button("test", x, y, w, h);
    assert((stub_gradient_color & 0xFFFFFFu) == ((uint32_t)blend_color(ui_purple, RGB(255,255,255), 0.05) & 0xFFFFFFu));
    press_points_drop(7);
    int count = stub_glow_n; button("test", x, y, w, h);
    assert(stub_glow_n == count + 1 && stub_glow_alpha > 0.99);
    update_button_press(); button("test", x, y, w, h);
    assert(stub_glow_alpha > 0 && stub_glow_alpha < 1);
    int bounced = 0;
    for (int i = 0; i < 60; i++) { update_button_press(); if (press_button_scale(x,y,w,h) < 0.999) bounced = 1; }
    assert(bounced && press_button_scale(x,y,w,h) == 1);
    press_points_add(250, 130, 8); button("test", x, y, w, h);
    press_points_move(700, 130, 8); press_points_drop(8);
    for (int i=0; i<60; i++) update_button_press();
    assert(press_button_scale(x,y,w,h) == 1 && button_press_k(x,y,w,h) == 0);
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
    glows = stub_glow_n;
    logic_touch(lx + lw + 4, ly + lh * 0.5, 2, 43); logic_draw();
    assert(stub_glow_n > glows && fabs(stub_glow_x - (lx + lw + 4)) < 0.01);
    logic_touch(lx + lw * 0.65, ly + lh * 0.5, 1, 43);
    assert(press_held[slot] == 0 && t_dir == 1 && t_target == ST_MODES);
    t_dir = 0; t_target = 0;
    for (int i = 0; i < 60; i++) { update_button_press(); logic_draw(); }
    assert(press_button_scale(lx,ly,lw,lh) == 1);
    logic_touch(lx + lw * 0.5, ly + lh * 0.5, 0, 44); logic_draw();
    slot = press_button_slot(lx,ly,lw,lh); assert(slot >= 0 && press_held[slot] == 1);
    logic_touch(0,0,3,-1); assert(press_held[slot] == 0);
    /* Battle's Back button must brighten rather than darken. */
    press_points_clear(); press_pulses_clear(); ui_act_reset();
    game_state = ST_SOLO; finished=0;
    double bx=battle_back_x(), by=battle_back_y();
    press_points_add(bx+btn_w/2, by+btn_h/2, 49); draw_battle_back();
    assert((stub_gradient_color & 0xffffffu) ==
           ((uint32_t)blend_color(ui_purple, RGB(255,255,255), 0.05) & 0xffffffu));
    press_points_drop(49);
    /* Class pill beats its enclosing scroll card and keeps the drag captured. */
    press_points_clear(); press_pulses_clear(); ui_act_reset();
    game_state = ST_CLASSES; player_class = CLASS_ORDINARY; classes_scroll = 0;
    classes_swipe_reset();
    double cx = classes_card_x(0) + class_pick_inset(), cy = class_pick_y();
    double cw = class_pick_w(), ch = class_pick_h * 1.05;
    double start_scroll = classes_scroll;
    logic_touch(cx + cw/2, cy + ch/2, 0, 50); logic_draw();
    slot = press_button_slot(cx,cy,cw,ch); assert(slot >= 0 && press_held[slot]);
    for (int i=0;i<20;i++) { update_button_press(); logic_draw(); }
    assert(press_button_scale(cx,cy,cw,ch)>1.045);
    logic_touch(cx + cw + 40, cy + ch/2, 2, 50); logic_draw();
    assert(classes_scroll == start_scroll);
    for (int i=0;i<30;i++) { update_button_press(); logic_draw(); }
    assert(fabs(press_button_scale(cx,cy,cw,ch)-1)<0.001);
    logic_touch(cx + cw/2, cy + ch/2, 2, 50); update_button_press(); logic_draw();
    assert(press_held[slot] && button_press_k(cx,cy,cw,ch)>0);
    logic_touch(cx + cw/2, cy + ch/2, 1, 50); assert(!press_held[slot]);
    /* Normal card swipes remain scrollable. */
    logic_touch(classes_card_x(0)+cw/2, classes_top()+30, 0, 51);
    logic_touch(classes_card_x(0)+cw/2-60, classes_top()+30, 2, 51);
    assert(classes_scroll_needed()==0 || classes_scroll>start_scroll);
    logic_touch(0,0,3,51);
    /* An unlocked skin gets its own select pill and the same hold effects. */
    press_points_clear(); press_pulses_clear(); ui_act_reset();
    game_state = ST_SKINS; player_class = CLASS_ORDINARY;
    double sc = skin_card_scale(skin_at_index(player_class, 0));
    double sw = skins_card_w_fit()*sc;
    double spw=sw*0.72, sph=34*sc;
    double sx = skins_card_x(0)+(skins_card_w_fit()-sw)/2+(sw-spw)/2;
    double sy = skins_top()+(skin_card_h-skin_card_h*sc)/2+(skin_status_y()-skins_top()-5)*sc;
    logic_touch(sx+spw/2,sy+sph/2,0,52); logic_draw();
    slot=press_button_slot(sx,sy,spw,sph); assert(slot>=0 && press_held[slot]);
    for (int i=0;i<20;i++) { update_button_press(); logic_draw(); }
    assert(press_button_scale(sx,sy,spw,sph)>1.045);
    logic_touch(sx+spw+30,sy+sph/2,2,52); logic_draw();
    for (int i=0;i<30;i++) { update_button_press(); logic_draw(); }
    assert(fabs(press_button_scale(sx,sy,spw,sph)-1)<0.001 && button_press_k(sx,sy,spw,sph)==0);
    logic_touch(sx+spw/2,sy+sph/2,2,52); update_button_press(); logic_draw();
    assert(button_press_k(sx,sy,spw,sph)>0);
    logic_touch(sx+spw/2,sy+sph/2,1,52); assert(!press_held[slot]);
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
