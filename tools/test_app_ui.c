#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static int screen_w=360, screen_h=800, keyboard_open;
static int check_wave, wave_rows, access_kind=-1;
static float wave_min_x=16, wave_max_x=114, wave_min_y=420, wave_max_y=460;
static int ds_open_access_settings(int kind) { access_kind=kind; return 1; }
static double dt=.05;
static char keyboard_text[384];
static double clamp(double x,double a,double b) { return x<a?a:x>b?b:x; }
static void rect(float x,float y,float w,float h,uint32_t c) {
 if(check_wave) {
  assert(x >= wave_min_x && x+w <= wave_max_x+0.01f && y >= wave_min_y && y+h <= wave_max_y+0.01f);
  assert(w>0 && h>0 && (c>>24)>0); ++wave_rows;
 }
}
static void roundrect(float x,float y,float w,float h,float r,uint32_t c) {(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;}
static void circle(float x,float y,float r,uint32_t c) {(void)x;(void)y;(void)r;(void)c;}
static void line(float x,float y,float a,float b,float w,uint32_t c) {(void)x;(void)y;(void)a;(void)b;(void)w;(void)c;}
static void text_scaled_color(const char *str,float x,float y,uint32_t c,float size) {assert(str);(void)x;(void)y;(void)c;(void)size;}
static int text_ink_width(const char *str) {return (int)strlen(str)*12;}
static int text_ink_height(const char *str) {(void)str; return 20;}
static int text_ink_top(const char *str) {(void)str; return 0;}
static void ds_gfx_scissor(double x,double y,double w,double h) {(void)x;(void)y;(void)w;(void)h;}
static void keyboard_clear(void) {keyboard_text[0]=0;}
static void keyboard_type(const char *s) {snprintf(keyboard_text,sizeof(keyboard_text),"%s",s);}
static void keyboard_show(void) {keyboard_open=1;}
static void keyboard_hide(void) {keyboard_open=0;}
static int keyboard_visible(void) {return keyboard_open;}
static int keyboard_enter_pressed(void) {return 0;}
static void keyboard_get_text_to(char *s,size_t n) {snprintf(s,n,"%s",keyboard_text);}
#include "game/app_ui.inc"
static void click(int id) { AppBox b=app_box(id); float s=app_scale(), y=b.y+b.h/2-(app_is_content(id)?app_scroll:0), x=b.x+b.w/2; app_touch(app_left()+x*s,y*s,0,1); app_touch(app_left()+x*s,y*s,1,1); }
int main(void) {
 app_reset(); app_draw(); assert(!app_dark && app_notif && app_category==0 && app_banner);
 app_touch(65,440,0,42);
 for(int i=0;i<14;i++) { app_update(); }
 assert(app_ripple_button==APP_FILLED && app_ripple_release<0 && app_ripple_time>=0.249f);
 app_touch(65,440,1,42); assert(app_ripple_button==APP_FILLED && app_ripple_release==0);
 app_update(); assert(app_ripple_button==APP_FILLED && app_ripple_release>0);
 check_wave=1; wave_rows=0; app_button(APP_FILLED,NULL,0,app_fg(),20); check_wave=0; assert(wave_rows>0);
 for(int i=0;i<4;i++) { app_update(); } assert(app_ripple_button==APP_FILLED);
 for(int i=0;i<5;i++) { app_update(); } assert(app_ripple_button==0);
 app_touch(65,440,0,42); app_update(); app_touch(65,440,1,42);
 for(int i=0;i<5;i++) app_update();
 assert(app_ripple_button==APP_FILLED && app_ripple_time>=0.249f);
 check_wave=1; wave_rows=0; app_button(APP_FILLED,NULL,0,app_fg(),20); check_wave=0; assert(wave_rows>0);
 for(int i=0;i<9;i++) { app_update(); } assert(app_ripple_button==0);
 app_reset();
 int progress = app_progress; for(int i=0;i<31;i++) app_update(); assert(app_progress==progress+1);
 app_touch(40,350,0,1); app_touch(200,280,1,1); assert(app_category==0);
 click(APP_THEME); assert(app_dark); click(APP_THEME); assert(!app_dark);
 click(APP_CHIP1); assert(app_category==1 && app_undo==UNDO_CHIP); click(APP_SNACK_ACTION); assert(app_category==0);
 click(APP_BANNER); assert(!app_banner); click(APP_SNACK_ACTION); assert(app_banner);
 click(APP_INPUT); assert(keyboard_open); keyboard_type("hello"); app_update(); assert(!strcmp(app_input,"hello")); click(APP_TONAL); assert(!app_input[0] && app_undo==UNDO_TEXT); click(APP_SNACK_ACTION); assert(!strcmp(app_input,"hello"));
 click(APP_OUTLINED); assert(app_dialog); click(APP_DIALOG_CANCEL); assert(!app_dialog); click(APP_OUTLINED); assert(app_dialog); assert(app_back() && !app_dialog);
 app_touch(180,760,0,17); app_update(); app_touch(180,760,1,17);
 wave_min_x=128; wave_max_x=232; wave_min_y=736; wave_max_y=776;
 check_wave=1; wave_rows=0; app_button(APP_NAV1,NULL,0,app_fg(),16); check_wave=0; assert(wave_rows>0);
 assert(app_nav==1); app_draw();
 click(APP_ACCESS_APPS); assert(access_kind==0); click(APP_ACCESS_SPECIAL); assert(access_kind==1); click(APP_ACCESS_ADMIN); assert(access_kind==2);
 click(APP_NAV0); assert(app_nav==0); click(APP_NOTIF); assert(!app_notif);
 assert(app_switch_pos[1]==1); app_update(); assert(app_switch_pos[1]>0 && app_switch_pos[1]<1);
 float mid=app_switch_pos[1]; app_update(); assert(app_switch_pos[1]<mid);
 for(int i=0;i<5;i++) { app_update(); } assert(app_switch_pos[1]==0);
 click(APP_THEME); assert(app_dark && app_theme_pos==0); app_update(); assert(app_theme_pos>0 && app_theme_pos<1);
 app_activate(APP_OUTLINED); assert(app_dialog && app_dialog_anim==0); app_update(); assert(app_dialog_anim>0 && app_dialog_anim<1); app_back(); app_update(); assert(app_dialog_anim==0);
 app_touch(200,600,0,1); app_touch(200,200,2,1); app_touch(200,200,1,1); assert(app_scroll>0); app_draw();
 app_scroll=0; app_touch(50,350,0,1); assert(app_ripple_button==APP_CHIP0); app_touch(0,0,3,1); assert(app_pointer==-1);
 screen_w=800; screen_h=360; app_reset(); assert(fabsf(app_scale()-1.0f)<0.001f); app_draw(); click(APP_THEME); assert(app_dark);
 screen_w=1080; screen_h=1920; app_reset(); click(APP_THEME); assert(app_dark); app_draw();
 app_scroll = app_max_scroll(); click(APP_LOG); assert(app_input_focus==2 && keyboard_open); keyboard_type("edited log"); app_update(); assert(!strcmp(app_log,"edited log")); assert(app_back());
 assert((app_surface() & 255) == ((app_surface() >> 8)&255) && (app_surface() & 255)==((app_surface()>>16)&255));
 puts("Material UI controls, undo, scrolling, keyboard and themes: OK");
}
