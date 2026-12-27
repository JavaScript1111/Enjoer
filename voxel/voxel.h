/* voxel.h - Cubic Battle 4: Voxel - public API for the platform mains. */
#ifndef CB4_VOXEL_GAME_H
#define CB4_VOXEL_GAME_H

#include <stdint.h>

/* Normalized keys - platform mains translate Win32 VK_* / Android AKEYCODE_* */
enum {
    VKEY_W = 1, VKEY_A, VKEY_S, VKEY_D,
    VKEY_JUMP, VKEY_DASH, VKEY_SUPER, VKEY_ATTACK,
    VKEY_LEFT, VKEY_RIGHT, VKEY_CONFIRM, VKEY_ESCAPE
};

int  voxel_init(const char *assetsDir);   /* assetsDir may end with '/' or not */
void voxel_shutdown(void);
void voxel_resize(int w, int h);          /* reserved; render size is fixed */
void voxel_frame(float dt);               /* advance and render */

/* input: pass normalized VKEY_* codes */
void voxel_key(int vkey, int down);
/* mouse look deltas in render pixels (FPS-style) */
void voxel_mouse_move(float dx, float dy);
/* absolute mouse position in render pixels (for menu clicks) */
void voxel_mouse_pos(float x, float y);
/* button: 0 = left attack/confirm */
void voxel_mouse_button(int button, int down);
/* touch (Android): phase 0=down, 1=move, 2=up; positions in render pixels */
void voxel_touch(int id, float x, float y, int phase);
void voxel_set_touch_buttons(int enabled);
int  voxel_touch_buttons_enabled(void);

/* 0 = menu-style absolute cursor, 1 = battle-style relative locked cursor */
int  voxel_input_mode(void);
/* set when the user pressed Escape in the menu (PC: quit app, Android: exit) */
int  voxel_quit_requested(void);

/* returns and clears the last audio event id (0 = none) */
enum { AU_NONE, AU_PUNCH_HIT, AU_SWING, AU_DASH, AU_SUPER, AU_KO, AU_CLICK, AU_INTRO, AU_VICTORY, AU_DEFEAT, AU_HURT };
int  voxel_audio_event(void);

/* platform blits this buffer to the window/surface (RGBA8, 640x360) */
const uint32_t *voxel_framebuffer(int *w, int *h);

#endif
