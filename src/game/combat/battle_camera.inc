/* A battle is larger than the display. The camera keeps the local fighter in
 * view while the render translation leaves HUD and touch controls in screen
 * space. World coordinates stay authoritative for simulation and networking. */

/* Reduce the already compact arena by another 25%, including the minimum
 * dimensions used on smaller phones. */
#define BATTLE_WORLD_SCALE 1.224
#define BATTLE_WORLD_MIN_W 489.6
#define BATTLE_WORLD_MIN_H 275.4

/* A further 5% slower exponential follow makes camera movement gentler while
 * it continues to track the local player and clamp only at map edges. */
#define BATTLE_CAMERA_FOLLOW 4.0375

static double battle_camera_x;
static double battle_camera_y;

static double battle_world_w(void) { return fmax((double)screen_w * BATTLE_WORLD_SCALE, BATTLE_WORLD_MIN_W); }
static double battle_world_h(void) { return fmax((double)screen_h * BATTLE_WORLD_SCALE, BATTLE_WORLD_MIN_H); }

static double battle_world_center_x(void) { return battle_world_w() * 0.5; }
static double battle_world_center_y(void) { return battle_world_h() * 0.5; }

static double battle_camera_max_x(void) { return fmax(0, battle_world_w() - screen_w); }
static double battle_camera_max_y(void) { return fmax(0, battle_world_h() - screen_h); }

static void battle_camera_clamp(void) {
    battle_camera_x = clamp(battle_camera_x, 0, battle_camera_max_x());
    battle_camera_y = clamp(battle_camera_y, 0, battle_camera_max_y());
}

static void battle_camera_reset(void) {
    if (player == NULL) {
        battle_camera_x = 0;
        battle_camera_y = 0;
        return;
    }
    battle_camera_x = player->x - screen_w * 0.5;
    battle_camera_y = player->y - screen_h * 0.5;
    battle_camera_clamp();
}

static void battle_camera_follow(void) {
    double wanted_x;
    double wanted_y;
    double k;
    if ((game_state != ST_SOLO && game_state != ST_ONLINE) || player == NULL) {
        battle_camera_x = 0;
        battle_camera_y = 0;
        return;
    }
    wanted_x = clamp(player->x - screen_w * 0.5, 0, battle_camera_max_x());
    wanted_y = clamp(player->y - screen_h * 0.5, 0, battle_camera_max_y());
    /* Exponential smoothing is independent of frame rate.  The target is
     * always the fighter's centre; only the clamped arena limits can keep it
     * from moving farther at an edge. */
    k = 1.0 - exp(-fmax(0, dt) * BATTLE_CAMERA_FOLLOW);
    battle_camera_x = battle_camera_x + (wanted_x - battle_camera_x) * k;
    battle_camera_y = battle_camera_y + (wanted_y - battle_camera_y) * k;
    battle_camera_clamp();
}

static void battle_camera_begin(void) { ds_gfx_world_offset(-battle_camera_x, -battle_camera_y); }
static void battle_camera_end(void) { ds_gfx_world_offset(0, 0); }
