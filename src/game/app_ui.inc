/* Enjoer Drive — endless 3D car game. Drive through a tunnel, avoid cars. */
/* Landscape orientation, monochrome grays with colored accents, offline. */

#include <stdlib.h>
#include <math.h>

/* ---- Screens ------------------------------------------------------------ */
enum { SCR_DRIVING, SCR_GAME_OVER };

/* ---- Game state --------------------------------------------------------- */
static int game_screen;
static int game_running;
static int game_crashed;
static float game_car_x;      /* lateral position (-3..+3 lanes) */
static float game_car_yaw;    /* steering angle */
static float game_car_z;      /* forward position (distance into tunnel) */
static float game_speed;      /* km/h */
static float game_distance;   /* meters driven */
static float game_score;      /* score */
static float game_spawn_timer;
static float game_steer_target;  /* -1..+1 target steer */
static float game_steer_current; /* -1..+1 current steer (smoothed) */

/* ---- Enemy cars --------------------------------------------------------- */
#define MAX_CARS 16
typedef struct { float x, z, w, active; } Car;
static Car cars[MAX_CARS];

/* ---- Virtual coordinates: always landscape 1920x1080 -------------------- */
static float vw = 1920.0f, vh = 1080.0f;

static float to_vx(float px) { return px * vw / (float)screen_w; }
static float to_sx(float vx) { return vx * (float)screen_w / vw; }
static float to_sy(float vy) { return vy * (float)screen_h / vh; }
static float app_scale(void) { return fmaxf(0.1f, fminf(screen_w / 1920.0f, screen_h / 1080.0f)); }

/* ---- Colors: monochrome grays (R=G=B) + colored accents ----------------- */
static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v << 8) | (v << 16); }
static uint32_t app_surface(void) { return app_gray(15); }   /* very dark */
static uint32_t app_panel(void) { return app_gray(25); }     /* dark panels */
static uint32_t app_fg(void) { return app_gray(240); }       /* light text */
static uint32_t app_muted(void) { return app_gray(140); }    /* muted text */
static uint32_t app_primary(void) { return 0xff6750a4u; }    /* purple accent */
static uint32_t app_onprimary(void) { return 0xffffffffu; }
static uint32_t app_player_color(void) { return 0xff34c759u; }  /* green - player car */
static uint32_t app_enemy_color(void) { return 0xffff3b30u; }   /* red - enemy car */
static uint32_t app_warn_color(void) { return 0xffffa500u; }    /* orange - danger */

/* ---- Drawing helpers ---------------------------------------------------- */
static void app_text(float x, float y, const char *str, float size, uint32_t c) {
    float s = app_scale();
    text_scaled_color(str, to_sx(x), to_sy(y) + size * s * 3.0f, c, size * s);
}
static void app_center(float cx, float y, const char *str, float size, uint32_t c) {
    app_text(cx - text_ink_width(str) * size * app_scale() * 0.5f, y, str, size, c);
}
static void app_rect(float x, float y, float w, float h, float r, uint32_t c) {
    float s = app_scale();
    roundrect(to_sx(x), to_sy(y), to_sx(w), to_sy(h), r * s, c);
}
/* ---- Helpers ------------------------------------------------------------ */
static void car_reset(Car *c) {
    c->active = 0;
    c->x = 0; c->z = 0; c->w = 0;
}

/* ---- Reset -------------------------------------------------------------- */
static void app_reset(void) {
    game_screen = SCR_DRIVING;
    game_running = 1;
    game_crashed = 0;
    game_car_x = 0;
    game_car_yaw = 0;
    game_car_z = 5.0f;
    game_speed = 60.0f;
    game_distance = 0;
    game_score = 0;
    game_spawn_timer = 0;
    game_steer_target = 0;
    game_steer_current = 0;
    for (int i = 0; i < MAX_CARS; i++) car_reset(&cars[i]);
    /* Seed a few cars ahead of the player. */
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < MAX_CARS; j++) {
            if (!cars[j].active) {
                cars[j].active = 1;
                cars[j].x = (float)((rand() % 400) - 200) / 100.0f;
                cars[j].z = game_car_z + 35.0f + (float)(rand() % 55);
                cars[j].w = 0.9f;
                break;
            }
        }
    }
}

/* ---- Update ------------------------------------------------------------- */
static void app_update(void) {
    float step = (float)fminf(dt, 0.05);
    if (!game_running || game_crashed) return;

    /* Smooth steering toward target. */
    float steer_diff = game_steer_target - game_steer_current;
    game_steer_current += steer_diff * step * 6.0f;
    if (game_steer_current < -1.0f) game_steer_current = -1.0f;
    if (game_steer_current > 1.0f) game_steer_current = 1.0f;
    game_car_x = game_steer_current * 3.0f;
    game_car_yaw = game_steer_current * 0.4f;

    /* Forward motion through the tunnel. */
    float move = game_speed * step * 0.1f;
    game_car_z += move;
    game_distance += move;
    game_score += step * 10.0f;

    /* Gradually speed up. */
    game_speed += step * 2.0f;
    if (game_speed > 220.0f) game_speed = 220.0f;

    /* Spawn enemy cars. */
    game_spawn_timer += step;
    if (game_spawn_timer > 1.2f) {
        game_spawn_timer = 0;
        for (int i = 0; i < MAX_CARS; i++) {
            if (!cars[i].active) {
                cars[i].active = 1;
                cars[i].x = (float)((rand() % 500) - 250) / 100.0f; /* -2.5..+2.5 */
                cars[i].z = game_car_z + 35.0f + (float)(rand() % 55);
                cars[i].w = 0.8f + (float)(rand() % 120) / 200.0f;
                break;
            }
        }
    }

    /* Enemy cars stay stationary; player drives past them. */
    for (int i = 0; i < MAX_CARS; i++) {
        if (!cars[i].active) continue;
        float dx = cars[i].x - game_car_x;
        float dz = cars[i].z - game_car_z;
        if (dz < -6.0f) { car_reset(&cars[i]); continue; }
        /* Only cars ahead can crash into the player. */
        if (dz > 0.0f && fabsf(dx) < 1.3f && fabsf(dz) < 1.6f) {
            game_crashed = 1;
            game_running = 0;
            game_screen = SCR_GAME_OVER;
        }
    }
}

/* ---- Touch -------------------------------------------------------------- */
static void app_touch(float px, float py, int action, int id) { (void)id; (void)py;
    float x = to_vx(px);
    float w = vw;

    if (game_screen == SCR_GAME_OVER) {
        if (action == 1) app_reset();
        return;
    }

    if (action == 0 || action == 2) {
        /* Drag: steer proportionally on each half. */
        if (x < w * 0.5f) {
            game_steer_target = (x - w * 0.25f) / (w * 0.25f);
        } else {
            game_steer_target = (x - w * 0.75f) / (w * 0.25f);
        }
        if (game_steer_target < -1.0f) game_steer_target = -1.0f;
        if (game_steer_target > 1.0f) game_steer_target = 1.0f;
    } else if (action == 1) {
        /* Tap. */
        if (x < w * 0.5f) {
            /* Left tap: steer to tapped position. */
            game_steer_target = (x - w * 0.25f) / (w * 0.25f);
            if (game_steer_target < -1.0f) game_steer_target = -1.0f;
            if (game_steer_target > 1.0f) game_steer_target = 1.0f;
        } else {
            /* Right tap: toggle speed. */
            game_speed = game_speed > 100.0f ? 60.0f : 120.0f;
        }
    }
}

static int app_back(void) {
    if (game_screen == SCR_GAME_OVER) { app_reset(); return 1; }
    if (game_running) { game_running = 0; return 1; }
    return 0;
}

/* ---- Draw: projected enemy car sprite ----------------------------------- */
static void draw_enemy_car(float sx, float sy, float cw, float ch, uint32_t color) {
    app_rect(sx - cw * 0.5f, sy - ch * 0.5f, cw, ch, 10, color);
    /* Window stripe. */
    app_rect(sx - cw * 0.3f, sy - ch * 0.25f, cw * 0.6f, ch * 0.5f, 4, app_gray(60));
}

/* ---- Draw: driving screen ----------------------------------------------- */
static void draw_driving(float w, float h) {
    /* Render the 3D tunnel (clears screen, draws corridor walls/floor/ceiling). */
    ds_gfx_corridor(game_car_x, game_car_z, game_car_yaw, -0.25f, 0, 0, 0);

    /* Horizon and road bottom for sprite projection. */
    float horizon = h * 0.40f;
    float road_bottom = h * 0.88f;

    /* Draw enemy cars projected into 3D space. */
    for (int i = 0; i < MAX_CARS; i++) {
        if (!cars[i].active) continue;
        float dz = cars[i].z - game_car_z;
        if (dz <= 2.5f || dz > 90.0f) continue;
        float scale = 220.0f / dz;
        float sx = w * 0.5f + (cars[i].x - game_car_x) * scale * 55.0f;
        float sy = horizon + (road_bottom - horizon) * (1.0f - dz / 90.0f);
        float cw = cars[i].w * scale * 50.0f;
        float ch = cw * 0.75f;
        if (sx < -cw * 2 || sx > w + cw * 2) continue;
        uint32_t col = app_enemy_color();
        if (dz < 5.0f) col = app_warn_color(); /* very close: warn */
        draw_enemy_car(sx, sy, cw, ch, col);
    }

    /* Player car at bottom center. */
    float pw = 130, ph = 75;
    float px = w * 0.5f - pw * 0.5f;
    float py = road_bottom - ph;
    app_rect(px, py, pw, ph, 12, app_player_color());
    app_rect(px + 14, py + 12, pw - 28, ph - 24, 8, app_gray(55));
    app_rect(px + 22, py + 30, 26, 22, 6, app_gray(35));
    app_rect(px + pw - 48, py + 30, 26, 22, 6, app_gray(35));

    /* HUD: speed, distance, score. */
    char buf[64];
    snprintf(buf, sizeof(buf), "SPEED: %.0f km/h", game_speed);
    app_text(40, 40, buf, 0.55f, app_fg());
    snprintf(buf, sizeof(buf), "DIST: %.0f m", game_distance);
    app_text(40, 90, buf, 0.55f, app_fg());
    snprintf(buf, sizeof(buf), "SCORE: %.0f", game_score);
    app_text(w - 300, 40, buf, 0.55f, app_primary());

    /* Steering indicator (left bottom). */
    app_rect(40, h - 140, 220, 44, 12, app_panel());
    float indicator_x = 40 + (game_steer_current + 1.0f) * 55.0f;
    app_rect(indicator_x, h - 140, 44, 44, 10, app_primary());
    app_center(150, h - 102, "STEER", 0.45f, app_muted());

    /* Speed toggle hint (right bottom). */
    app_rect(w - 260, h - 140, 220, 44, 12, app_panel());
    app_center(w - 150, h - 102, "TAP: SPEED", 0.45f, app_muted());
}

/* ---- Draw: game over ---------------------------------------------------- */
static void draw_game_over(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());
    app_center(w * 0.5f, h * 0.38f, "CRASHED", 1.5f, app_enemy_color());
    char buf[64];
    snprintf(buf, sizeof(buf), "Distance: %.0f m", game_distance);
    app_center(w * 0.5f, h * 0.52f, buf, 0.55f, app_fg());
    snprintf(buf, sizeof(buf), "Score: %.0f", game_score);
    app_center(w * 0.5f, h * 0.58f, buf, 0.55f, app_fg());
    snprintf(buf, sizeof(buf), "Max speed: %.0f km/h", game_speed);
    app_center(w * 0.5f, h * 0.64f, buf, 0.45f, app_muted());
    app_rect(w * 0.25f, h * 0.76f, w * 0.5f, 80, 22, app_primary());
    app_center(w * 0.5f, h * 0.76f + 40, "DRIVE AGAIN", 0.65f, app_onprimary());
}

/* ---- Draw --------------------------------------------------------------- */
static void app_draw(void) {
    float w = vw, h = vh;
    if (game_screen == SCR_DRIVING) {
        draw_driving(w, h);
    } else {
        draw_game_over(w, h);
    }
}

/* ---- Forward declarations for lifecycle --------------------------------- */
static void app_reset(void);
static void app_update(void);
static void app_draw(void);
static int app_back(void);
static void app_touch(float px, float py, int action, int id);
