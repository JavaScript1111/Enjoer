/* Enjoer Plague —horizontal/vertical strategy in the style of Plague Inc.
 * Infect the world, evolve the pathogen, stop the cure. Supports portrait and landscape. */
#include <stdlib.h>

/* ---- Screens and tabs --------------------------------------------------- */
enum { SCR_MAP, SCR_DISEASE, SCR_GAME_OVER };
enum { TAB_DISEASE, TAB_TRANSMISSION, TAB_SYMPTOMS, TAB_ABILITIES };

/* ---- Game speed --------------------------------------------------------- */
enum { SPEED_PAUSED, SPEED_NORMAL, SPEED_FAST, SPEED_ULTRA };

/* ---- World regions (simplified map, ~22 zones) -------------------------- */
enum {
    REG_NORTH_AMERICA, REG_SOUTH_AMERICA, REG_EUROPE, REG_RUSSIA, REG_CHINA,
    REG_INDIA, REG_MIDDLE_EAST, REG_NORTH_AFRICA, REG_SOUTHERN_AFRICA, REG_CENTRAL_ASIA,
    REG_SOUTHEAST_ASIA, REG_JAPAN, REG_INDONESIA, REG_AUSTRALIA, REG_GREENLAND,
    REG_ICELAND, REG_MADAGASCAR, REG_NEW_ZEALAND, REG_CARIBBEAN, REG_SOUTH_AFRICA,
    REG_CENTRAL_AMERICA, REG_ARABIAN_PENINSULA, REG_REGIONS
};

static int screen_is_landscape;


/* ---- Game state --------------------------------------------------------- */
static int game_screen, game_speed, game_paused;
static int game_running, game_won, game_lost;
static int game_day, game_month, game_year;
static float game_time_acc;
static float game_dna, game_dna_total;
static float game_infected, game_dead;
static float game_cure;
static float game_infectivity, game_severity, game_lethality;
static int game_region_infected[REG_REGIONS];
static int game_region_pop[REG_REGIONS];
static float game_region_infection[REG_REGIONS];
static int game_region_border_closed[REG_REGIONS];
static int game_region_airport_closed[REG_REGIONS];
static int game_region_port_closed[REG_REGIONS];
static int game_region_discovered[REG_REGIONS];

static int game_symptom_owned[16];
static int game_symptom_unlocked[16];
static int game_selected_symptom;

static int game_trans_owned[12];
static int game_ability_owned[8];

/* ---- Virtual coordinate helpers (supports portrait and landscape) ------- */
static void app_virtual_size(float *w, float *h) {
    if (screen_is_landscape) { *w = 1920; *h = 1080; }
    else { *w = 1080; *h = 1920; }
}
static float app_vx(float px) {
    float vw, vh; app_virtual_size(&vw, &vh);
    return px * vw / (float)screen_w;
}
static float app_vy(float py) {
    float vw, vh; app_virtual_size(&vw, &vh);
    return py * vh / (float)screen_h;
}
static float app_sx(float vx) {
    float vw, vh; app_virtual_size(&vw, &vh);
    return vx * (float)screen_w / vw;
}
static float app_sy(float vy) {
    float vw, vh; app_virtual_size(&vw, &vh);
    return vy * (float)screen_h / vh;
}
static float app_scale(void) { return fmaxf(0.1f, fminf(screen_w / 1080.0f, screen_h / 1920.0f)); }

/* ---- Colors (monochrome grays + purple accent + red/green) -------------- */
static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v << 8) | (v << 16); }
static uint32_t app_mix(uint32_t a, uint32_t b, float t) {
    unsigned r = (unsigned)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t + 0.5f);
    unsigned g = (unsigned)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t + 0.5f);
    unsigned bl = (unsigned)((a & 255) * (1 - t) + (b & 255) * t + 0.5f);
    return 0xff000000u | (r << 16) | (g << 8) | bl;
}
static uint32_t app_surface(void) { return app_gray(245); }
static uint32_t app_panel(void) { return app_gray(230); }
static uint32_t app_card(void) { return app_gray(220); }
static uint32_t app_fg(void) { return app_gray(30); }
static uint32_t app_primary(void) { return 0xff6750a4u; }      /* purple accent */
static uint32_t app_onprimary(void) { return 0xffffffffu; }
static uint32_t app_infect(void) { return 0xffff3b30u; }        /* red infection */
static uint32_t app_cure_color(void) { return 0xff34c759u; }    /* green cure */
static uint32_t app_dna_color(void) { return 0xffaf52deu; }     /* purple DNA */
/* ---- Drawing helpers ---------------------------------------------------- */
static void app_text(float x, float y, const char *str, float size, uint32_t c) {
    float s = app_scale();
    text_scaled_color(str, app_sx(x), app_sy(y) + size * s * 3.0f, c, size * s);
}
static void app_center(float cx, float y, const char *str, float size, uint32_t c) {
    app_text(cx - text_ink_width(str) * size * app_scale() * 0.5f, y, str, size, c);
}
static void app_rect(float x, float y, float w, float h, float r, uint32_t c) {
    float s = app_scale();
    roundrect(app_sx(x), app_sy(y), app_sx(w), app_sy(h), r * s, c);
}
static void app_circle(float x, float y, float r, uint32_t c) {
    float s = app_scale();
    circle(app_sx(x), app_sy(y), r * s, c);
}
static void app_line(float x1, float y1, float x2, float y2, float th, uint32_t c) {
    float s = app_scale();
    line(app_sx(x1), app_sy(y1), app_sx(x2), app_sy(y2), th * s, c);
}

/* ---- Region data -------------------------------------------------------- */
static const char *region_names[REG_REGIONS] = {
    "Северная Америка", "Южная Америка", "Европа", "Россия", "Китай",
    "Индия", "Ближний Восток", "Северная Африка", "Южная Африка", "Центральная Азия",
    "Юго-Восточная Азия", "Япония", "Индонезия", "Австралия", "Гренландия",
    "Исландия", "Мадагаскар", "Новая Зеландия", "Карибы", "Южная Африка",
    "Центральная Америка", "Аравийский полуостров"
};
static const int region_pop_millions[REG_REGIONS] = {
    370, 430, 750, 145, 1440, 1400, 300, 250, 60, 280,
    660, 125, 275, 26, 56, 360, 28, 5, 44, 60,
    180, 470
};
static float region_vx[REG_REGIONS], region_vy[REG_REGIONS], region_vr[REG_REGIONS];
static int region_connections[REG_REGIONS][REG_REGIONS];

static void region_init_positions(void) {
    float vw, vh; app_virtual_size(&vw, &vh);
    float cx = vw * 0.5f, cy = vh * 0.42f;
    float rx = vw * 0.34f, ry = vh * 0.30f;
    /* Arrange regions in a rough world map layout. */
    region_vx[REG_NORTH_AMERICA] = cx - rx * 1.15f; region_vy[REG_NORTH_AMERICA] = cy - ry * 0.55f; region_vr[REG_NORTH_AMERICA] = 46;
    region_vx[REG_SOUTH_AMERICA] = cx - rx * 1.15f; region_vy[REG_SOUTH_AMERICA] = cy + ry * 0.30f; region_vr[REG_SOUTH_AMERICA] = 42;
    region_vx[REG_EUROPE] = cx - rx * 0.25f; region_vy[REG_EUROPE] = cy - ry * 0.45f; region_vr[REG_EUROPE] = 38;
    region_vx[REG_RUSSIA] = cx + rx * 0.45f; region_vy[REG_RUSSIA] = cy - ry * 0.35f; region_vr[REG_RUSSIA] = 50;
    region_vx[REG_CHINA] = cx + rx * 0.85f; region_vy[REG_CHINA] = cy - ry * 0.10f; region_vr[REG_CHINA] = 48;
    region_vx[REG_INDIA] = cx + rx * 0.70f; region_vy[REG_INDIA] = cy + ry * 0.05f; region_vr[REG_INDIA] = 42;
    region_vx[REG_MIDDLE_EAST] = cx + rx * 0.55f; region_vy[REG_MIDDLE_EAST] = cy + ry * 0.15f; region_vr[REG_MIDDLE_EAST] = 36;
    region_vx[REG_NORTH_AFRICA] = cx - rx * 0.05f; region_vy[REG_NORTH_AFRICA] = cy + ry * 0.25f; region_vr[REG_NORTH_AFRICA] = 40;
    region_vx[REG_SOUTHERN_AFRICA] = cx - rx * 0.05f; region_vy[REG_SOUTHERN_AFRICA] = cy + ry * 0.65f; region_vr[REG_SOUTHERN_AFRICA] = 34;
    region_vx[REG_CENTRAL_ASIA] = cx + rx * 0.50f; region_vy[REG_CENTRAL_ASIA] = cy - ry * 0.05f; region_vr[REG_CENTRAL_ASIA] = 38;
    region_vx[REG_SOUTHEAST_ASIA] = cx + rx * 0.95f; region_vy[REG_SOUTHEAST_ASIA] = cy + ry * 0.20f; region_vr[REG_SOUTHEAST_ASIA] = 38;
    region_vx[REG_JAPAN] = cx + rx * 1.05f; region_vy[REG_JAPAN] = cy - ry * 0.15f; region_vr[REG_JAPAN] = 30;
    region_vx[REG_INDONESIA] = cx + rx * 1.00f; region_vy[REG_INDONESIA] = cy + ry * 0.40f; region_vr[REG_INDONESIA] = 34;
    region_vx[REG_AUSTRALIA] = cx + rx * 1.15f; region_vy[REG_AUSTRALIA] = cy + ry * 0.55f; region_vr[REG_AUSTRALIA] = 40;
    region_vx[REG_GREENLAND] = cx - rx * 0.65f; region_vy[REG_GREENLAND] = cy - ry * 0.95f; region_vr[REG_GREENLAND] = 28;
    region_vx[REG_ICELAND] = cx - rx * 0.45f; region_vy[REG_ICELAND] = cy - ry * 0.55f; region_vr[REG_ICELAND] = 24;
    region_vx[REG_MADAGASCAR] = cx + rx * 0.20f; region_vy[REG_MADAGASCAR] = cy + ry * 0.75f; region_vr[REG_MADAGASCAR] = 26;
    region_vx[REG_NEW_ZEALAND] = cx + rx * 1.25f; region_vy[REG_NEW_ZEALAND] = cy + ry * 0.70f; region_vr[REG_NEW_ZEALAND] = 26;
    region_vx[REG_CARIBBEAN] = cx - rx * 1.05f; region_vy[REG_CARIBBEAN] = cy - ry * 0.05f; region_vr[REG_CARIBBEAN] = 28;
    region_vx[REG_CENTRAL_AMERICA] = cx - rx * 1.08f; region_vy[REG_CENTRAL_AMERICA] = cy - ry * 0.20f; region_vr[REG_CENTRAL_AMERICA] = 28;
    region_vx[REG_ARABIAN_PENINSULA] = cx + rx * 0.60f; region_vy[REG_ARABIAN_PENINSULA] = cy + ry * 0.22f; region_vr[REG_ARABIAN_PENINSULA] = 34;

    /* Build connection graph (travel routes between regions). */
    for (int i = 0; i < REG_REGIONS; i++)
        for (int j = 0; j < REG_REGIONS; j++)
            region_connections[i][j] = 0;
    /* Americas */
    region_connections[REG_NORTH_AMERICA][REG_SOUTH_AMERICA] = 1;
    region_connections[REG_NORTH_AMERICA][REG_EUROPE] = 1;
    region_connections[REG_NORTH_AMERICA][REG_CARIBBEAN] = 1;
    region_connections[REG_NORTH_AMERICA][REG_CENTRAL_AMERICA] = 1;
    region_connections[REG_SOUTH_AMERICA][REG_NORTH_AMERICA] = 1;
    region_connections[REG_SOUTH_AMERICA][REG_EUROPE] = 1;
    region_connections[REG_SOUTH_AMERICA][REG_SOUTHERN_AFRICA] = 1;
    region_connections[REG_CARIBBEAN][REG_NORTH_AMERICA] = 1;
    region_connections[REG_CARIBBEAN][REG_SOUTHERN_AFRICA] = 1;
    region_connections[REG_CENTRAL_AMERICA][REG_NORTH_AMERICA] = 1;
    region_connections[REG_CENTRAL_AMERICA][REG_SOUTH_AMERICA] = 1;
    /* Europe */
    region_connections[REG_EUROPE][REG_NORTH_AMERICA] = 1;
    region_connections[REG_EUROPE][REG_SOUTH_AMERICA] = 1;
    region_connections[REG_EUROPE][REG_RUSSIA] = 1;
    region_connections[REG_EUROPE][REG_NORTH_AFRICA] = 1;
    region_connections[REG_EUROPE][REG_MIDDLE_EAST] = 1;
    region_connections[REG_EUROPE][REG_ICELAND] = 1;
    region_connections[REG_EUROPE][REG_GREENLAND] = 1;
    /* Russia */
    region_connections[REG_RUSSIA][REG_EUROPE] = 1;
    region_connections[REG_RUSSIA][REG_CHINA] = 1;
    region_connections[REG_RUSSIA][REG_CENTRAL_ASIA] = 1;
    region_connections[REG_RUSSIA][REG_INDIA] = 1;
    region_connections[REG_RUSSIA][REG_JAPAN] = 1;
    /* Asia */
    region_connections[REG_CHINA][REG_RUSSIA] = 1;
    region_connections[REG_CHINA][REG_INDIA] = 1;
    region_connections[REG_CHINA][REG_SOUTHEAST_ASIA] = 1;
    region_connections[REG_CHINA][REG_JAPAN] = 1;
    region_connections[REG_CHINA][REG_INDONESIA] = 1;
    region_connections[REG_INDIA][REG_CHINA] = 1;
    region_connections[REG_INDIA][REG_RUSSIA] = 1;
    region_connections[REG_INDIA][REG_MIDDLE_EAST] = 1;
    region_connections[REG_INDIA][REG_SOUTHEAST_ASIA] = 1;
    region_connections[REG_MIDDLE_EAST][REG_INDIA] = 1;
    region_connections[REG_MIDDLE_EAST][REG_EUROPE] = 1;
    region_connections[REG_MIDDLE_EAST][REG_NORTH_AFRICA] = 1;
    region_connections[REG_MIDDLE_EAST][REG_ARABIAN_PENINSULA] = 1;
    region_connections[REG_ARABIAN_PENINSULA][REG_MIDDLE_EAST] = 1;
    region_connections[REG_ARABIAN_PENINSULA][REG_NORTH_AFRICA] = 1;
    region_connections[REG_NORTH_AFRICA][REG_EUROPE] = 1;
    region_connections[REG_NORTH_AFRICA][REG_MIDDLE_EAST] = 1;
    region_connections[REG_NORTH_AFRICA][REG_SOUTHERN_AFRICA] = 1;
    region_connections[REG_SOUTHERN_AFRICA][REG_NORTH_AFRICA] = 1;
    region_connections[REG_SOUTHERN_AFRICA][REG_MADAGASCAR] = 1;
    region_connections[REG_CENTRAL_ASIA][REG_RUSSIA] = 1;
    region_connections[REG_CENTRAL_ASIA][REG_CHINA] = 1;
    region_connections[REG_CENTRAL_ASIA][REG_INDIA] = 1;
    region_connections[REG_CENTRAL_ASIA][REG_MIDDLE_EAST] = 1;
    region_connections[REG_SOUTHEAST_ASIA][REG_CHINA] = 1;
    region_connections[REG_SOUTHEAST_ASIA][REG_INDIA] = 1;
    region_connections[REG_SOUTHEAST_ASIA][REG_INDONESIA] = 1;
    region_connections[REG_SOUTHEAST_ASIA][REG_AUSTRALIA] = 1;
    region_connections[REG_JAPAN][REG_CHINA] = 1;
    region_connections[REG_JAPAN][REG_RUSSIA] = 1;
    region_connections[REG_INDONESIA][REG_CHINA] = 1;
    region_connections[REG_INDONESIA][REG_SOUTHEAST_ASIA] = 1;
    region_connections[REG_INDONESIA][REG_AUSTRALIA] = 1;
    region_connections[REG_AUSTRALIA][REG_SOUTHEAST_ASIA] = 1;
    region_connections[REG_AUSTRALIA][REG_NEW_ZEALAND] = 1;
    region_connections[REG_AUSTRALIA][REG_INDONESIA] = 1;
    region_connections[REG_GREENLAND][REG_EUROPE] = 1;
    region_connections[REG_GREENLAND][REG_ICELAND] = 1;
    region_connections[REG_GREENLAND][REG_NORTH_AMERICA] = 1;
    region_connections[REG_ICELAND][REG_EUROPE] = 1;
    region_connections[REG_ICELAND][REG_GREENLAND] = 1;
    region_connections[REG_ICELAND][REG_NORTH_AMERICA] = 1;
    region_connections[REG_MADAGASCAR][REG_SOUTHERN_AFRICA] = 1;
    region_connections[REG_NEW_ZEALAND][REG_AUSTRALIA] = 1;
    region_connections[REG_NEW_ZEALAND][REG_SOUTHERN_AFRICA] = 1;
    region_connections[REG_CARIBBEAN][REG_NORTH_AMERICA] = 1;
    region_connections[REG_CARIBBEAN][REG_SOUTHERN_AFRICA] = 1;
    region_connections[REG_CENTRAL_AMERICA][REG_NORTH_AMERICA] = 1;
    region_connections[REG_CENTRAL_AMERICA][REG_SOUTH_AMERICA] = 1;
    /* Symmetrize connections. */
    for (int i = 0; i < REG_REGIONS; i++)
        for (int j = 0; j < REG_REGIONS; j++)
            if (region_connections[i][j])
                region_connections[j][i] = 1;
}

/* ---- Game state --------------------------------------------------------- */
static void app_reset(void) {
    game_screen = SCR_MAP;
    game_speed = SPEED_NORMAL;
    game_paused = 0;
    game_running = 1;
    game_won = 0;
    game_lost = 0;
    game_day = 1; game_month = 1; game_year = 2025;
    game_time_acc = 0;
    game_dna = 0; game_dna_total = 0;
    game_infected = 1; game_dead = 0; game_cure = 0;
    game_infectivity = 0.4f; game_severity = 0.05f; game_lethality = 0.01f;
    for (int i = 0; i < REG_REGIONS; i++) {
        game_region_infected[i] = 0;
        game_region_pop[i] = region_pop_millions[i] * 1000000;
        game_region_infection[i] = 0;
        game_region_border_closed[i] = 0;
        game_region_airport_closed[i] = 0;
        game_region_port_closed[i] = 0;
        game_region_discovered[i] = 0;
    }
    for (int i = 0; i < 16; i++) { game_symptom_owned[i] = 0; game_symptom_unlocked[i] = 0; }
    for (int i = 0; i < 12; i++) game_trans_owned[i] = 0;
    for (int i = 0; i < 8; i++) game_ability_owned[i] = 0;
    game_selected_symptom = -1;
    region_init_positions();

    /* Seed patient zero in North America. */
    game_region_infected[REG_NORTH_AMERICA] = 1;
    game_region_infection[REG_NORTH_AMERICA] = 0.001f;
    game_region_discovered[REG_NORTH_AMERICA] = 0;
}

/* ---- Distance (proper Euclidean) ---------------------------------------- */
static float region_distance(int a, int b) {
    float dx = region_vx[a] - region_vx[b];
    float dy = region_vy[a] - region_vy[b];
    return sqrtf(dx * dx + dy * dy);
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void game_update_stats(void) {
    game_infectivity = 0.4f; game_severity = 0.05f; game_lethality = 0.01f;
    for (int i = 0; i < 16; i++) {
        if (!game_symptom_owned[i]) continue;
        static const float inf[16] = {0.04f,0.06f,0.03f,0.0f,0.02f,-0.02f,0.0f,-0.05f,0.01f,0.02f,0.0f,-0.02f,0.0f,-0.01f,-0.01f,0.0f};
        static const float sev[16] = {0.02f,0.04f,0.02f,0.01f,0.03f,0.05f,0.0f,0.10f,0.01f,0.03f,0.0f,0.05f,0.02f,0.02f,0.01f,0.04f};
        static const float let[16] = {0.0f,0.01f,0.0f,0.0f,0.02f,0.04f,0.0f,0.30f,0.0f,0.02f,0.0f,0.04f,0.0f,0.0f,0.0f,0.20f};
        game_infectivity += inf[i]; game_severity += sev[i]; game_lethality += let[i];
    }
    game_infectivity = clampf(game_infectivity, 0.01f, 3.0f);
    game_severity = clampf(game_severity, 0.0f, 1.0f);
    game_lethality = clampf(game_lethality, 0.0f, 0.95f);
}

static void app_reset(void);
static void app_update(void);
static void app_draw(void);
static int app_back(void);
static void app_touch(float px, float py, int action, int id);
static void bubble_update(float dt);
static void bubble_spawn(float x, float y, int kind);

static void game_simulate(float dt) {
    if (!game_running || game_paused) return;
    if (game_speed == SPEED_PAUSED) return;
    float mult = (game_speed == SPEED_NORMAL) ? 1.0f : (game_speed == SPEED_FAST) ? 2.5f : 6.0f;
    game_time_acc += dt * mult;
    while (game_time_acc >= 1.0f) {
        game_time_acc -= 1.0f;
        game_day++;
        if (game_day > 30) { game_day = 1; game_month++; if (game_month > 12) { game_month = 1; game_year++; } }
        game_dna += 0.5f; game_dna_total += 0.5f;

        /* Cure progresses faster with severity. */
        game_cure += 0.10f * (1.0f + game_severity) * mult;
        if (game_cure > 100.0f) game_cure = 100.0f;

        /* Spread infection between connected regions. */
        for (int i = 0; i < REG_REGIONS; i++) {
            if (game_region_border_closed[i]) continue;
            for (int j = 0; j < REG_REGIONS; j++) {
                if (i == j || !region_connections[i][j]) continue;
                if (game_region_infection[j] <= 0) continue;
                float dist = region_distance(i, j);
                float route_mult = (game_region_airport_closed[j] || game_region_port_closed[j]) ? 0.15f : 1.0f;
                float chance = game_region_infection[j] * game_infectivity * 0.06f * mult * route_mult / (1.0f + dist * 0.0015f);
                game_region_infection[i] += chance;
            }
            /* Local growth. */
            game_region_infection[i] += game_region_infection[i] * game_infectivity * 0.08f * mult;
            if (game_region_infection[i] > 1.0f) game_region_infection[i] = 1.0f;
            if (game_region_infection[i] >= 0.001f && !game_region_infected[i]) {
                game_region_infected[i] = 1;
                bubble_spawn(region_vx[i], region_vy[i], 0);
            }
        }

        /* Random DNA bubbles in infected regions. */
        if ((int)(game_day * 30.0f) % 7 == 0) {
            int ri = (int)(game_day * 7.0f) % REG_REGIONS;
            if (game_region_infected[ri] && !game_region_border_closed[ri])
                bubble_spawn(region_vx[ri], region_vy[ri], 1);
        }

        /* Border closures when discovered and severe. */
        for (int i = 0; i < REG_REGIONS; i++) {
            if (!game_region_discovered[i] && game_region_infection[i] > 0.02f)
                game_region_discovered[i] = 1;
            if (game_region_discovered[i] && !game_region_border_closed[i] && game_severity > 0.3f && game_day % 4 == 0)
                game_region_border_closed[i] = 1;
            if (game_region_border_closed[i]) {
                game_region_airport_closed[i] = 1;
                game_region_port_closed[i] = 1;
            }
        }

        /* Deaths. */
        float new_dead = 0;
        for (int i = 0; i < REG_REGIONS; i++)
            new_dead += game_region_infection[i] * game_region_pop[i] * game_lethality * 0.0008f * mult;
        game_dead += new_dead;
        if (game_dead < 0) game_dead = 0;

        /* Total infected. */
        game_infected = 0;
        for (int i = 0; i < REG_REGIONS; i++)
            game_infected += game_region_infection[i] * game_region_pop[i];

        /* Win: all regions infected and most dead. */
        int all_infected = 1;
        for (int i = 0; i < REG_REGIONS; i++) {
            if (game_region_infection[i] < 0.01f) { all_infected = 0; break; }
        }
        if (all_infected && game_dead > game_infected * 0.6f) { game_won = 1; game_running = 0; game_screen = SCR_GAME_OVER; }

        /* Lose: cure 100% or everyone dead before full infection. */
        if (game_cure >= 100.0f) { game_lost = 1; game_running = 0; game_screen = SCR_GAME_OVER; }
        int any_healthy = 0;
        for (int i = 0; i < REG_REGIONS; i++) {
            if (game_region_pop[i] * (1.0f - game_region_infection[i]) > 1000) { any_healthy = 1; break; }
        }
        if (!any_healthy && game_dead < game_infected * 0.6f) { game_lost = 1; game_running = 0; game_screen = SCR_GAME_OVER; }
    }
}

static void app_update(void) {
    float step = (float)fminf(dt, 0.05);
    game_simulate(step);
    game_update_stats();
    bubble_update(step);
}

/* ---- Touch -------------------------------------------------------------- */
static int plague_hit_rect(float x, float y, float rx, float ry, float rw, float rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}
static int plague_hit_circle(float x, float y, float cx, float cy, float r) {
    float dx = x - cx, dy = y - cy;
    return dx * dx + dy * dy <= r * r;
}

static void app_touch(float px, float py, int action, int id) { (void)id;
    float vw, vh; app_virtual_size(&vw, &vh);
    float x = app_vx(px), y = app_vy(py);
    float w = vw, h = vh;

    if (action == 0) { /* down */ }
    else if (action == 1) { /* up */
        if (game_screen == SCR_MAP) {
            /* Top bar time controls. */
            if (plague_hit_rect(x, y, 40, 30, 100, 40)) game_speed = SPEED_PAUSED;
            else if (plague_hit_rect(x, y, 160, 30, 140, 40)) game_speed = SPEED_NORMAL;
            else if (plague_hit_rect(x, y, 320, 30, 140, 40)) game_speed = SPEED_FAST;
            else if (plague_hit_rect(x, y, 480, 30, 140, 40)) game_speed = SPEED_ULTRA;

            /* Region taps for DNA bubbles. */
            for (int i = 0; i < REG_REGIONS; i++) {
                if (plague_hit_circle(x, y, region_vx[i], region_vy[i], region_vr[i])) {
                    if (game_region_infected[i]) game_dna += 2.0f;
                    break;
                }
            }

            /* Disease button bottom left. */
            if (plague_hit_rect(x, y, 40, h - 110, 160, 70)) { game_screen = SCR_DISEASE; }
        } else if (game_screen == SCR_DISEASE) {
            /* Tab switches. */
            float ty = h * 0.18f, th = 50, tw = w * 0.22f;
            for (int t = 0; t < 4; t++) {
                if (plague_hit_rect(x, y, 40 + t * (tw + 10), ty, tw, th)) {
                    /* just visual tab switch handled by drawing; here we set nothing extra */
                }
            }
            /* Back button. */
            if (plague_hit_rect(x, y, 40, h - 90, 140, 50)) { game_screen = SCR_MAP; }
        } else if (game_screen == SCR_GAME_OVER) {
            if (plague_hit_rect(x, y, w * 0.25f, h * 0.72f, w * 0.5f, 80)) { app_reset(); }
        }
    }
}

static int app_back(void) {
    if (game_screen == SCR_DISEASE) { game_screen = SCR_MAP; return 1; }
    if (game_screen == SCR_MAP && game_running) { game_paused = !game_paused; return 1; }
    return 0;
}

/* ---- DNA bubbles -------------------------------------------------------- */
typedef struct { float x, y, vx, vy, life, kind; int active; } DnaBubble;
static DnaBubble bubbles[32];
static void bubble_spawn(float x, float y, int kind) {
    for (int i = 0; i < 32; i++) {
        if (!bubbles[i].active) {
            bubbles[i].active = 1;
            bubbles[i].x = x; bubbles[i].y = y;
            bubbles[i].vx = (float)((rand() % 200) - 100) * 0.3f;
            bubbles[i].vy = (float)((rand() % 100) - 50) * 0.2f - 1.0f;
            bubbles[i].life = 4.0f; bubbles[i].kind = (float)kind;
            return;
        }
    }
}

static void bubble_update(float dt) {
    for (int i = 0; i < 32; i++) {
        if (!bubbles[i].active) continue;
        bubbles[i].life -= dt;
        if (bubbles[i].life <= 0) { bubbles[i].active = 0; continue; }
        bubbles[i].x += bubbles[i].vx * dt;
        bubbles[i].y += bubbles[i].vy * dt;
        bubbles[i].vy += 0.5f * dt; /* gravity */
    }
}

/* ---- Drawing ------------------------------------------------------------ */
static void draw_top_bar(float w) {
    app_rect(0, 0, w, 70, 0, app_panel());
    const char *speeds[] = { "Пауза", "1x", "2x", "3x" };
    float bx[] = { 40, 160, 320, 480 };
    for (int i = 0; i < 4; i++) {
        int active = (game_speed == i);
        app_rect(bx[i], 30, 100, 40, 12, active ? app_primary() : app_card());
        app_center(bx[i] + 50, 50, speeds[i], 0.45f, active ? app_onprimary() : app_fg());
    }
    char date[32];
    snprintf(date, sizeof(date), "%d.%d.%d", game_day, game_month, game_year);
    app_center(w * 0.5f, 50, date, 0.55f, app_fg());
    char dna[32];
    snprintf(dna, sizeof(date), "DNA: %d", (int)game_dna);
    app_text(w - 220, 50, dna, 0.5f, app_dna_color());
}

static void draw_map(float w, float h) {
    app_rect(0, 70, w, h - 70 - 110, 0, app_surface());

    /* Travel routes. */
    for (int i = 0; i < REG_REGIONS; i++) {
        for (int j = i + 1; j < REG_REGIONS; j++) {
            if (!region_connections[i][j]) continue;
            int closed = game_region_border_closed[i] || game_region_border_closed[j];
            uint32_t col = closed ? app_gray(150) : app_mix(app_gray(120), app_infect(), clampf((game_region_infection[i]+game_region_infection[j])*2.0f, 0, 1));
            app_line(region_vx[i], region_vy[i], region_vx[j], region_vy[j], 2, col);
        }
    }

    /* Regions. */
    for (int i = 0; i < REG_REGIONS; i++) {
        float inf = game_region_infection[i];
        uint32_t col = app_mix(app_gray(160), app_infect(), clampf(inf * 4.0f, 0, 1));
        float r = region_vr[i] * (0.7f + 0.5f * inf);
        app_circle(region_vx[i], region_vy[i], r, col);
        app_center(region_vx[i], region_vy[i] + r + 14, region_names[i], 0.34f, app_fg());
        if (game_region_border_closed[i]) {
            app_line(region_vx[i] - r * 0.7f, region_vy[i] - r * 0.7f, region_vx[i] + r * 0.7f, region_vy[i] + r * 0.7f, 4, 0xffff0000u);
        }
    }

    /* DNA bubbles. */
    for (int i = 0; i < 32; i++) {
        if (!bubbles[i].active) continue;
        uint32_t col = (bubbles[i].kind == 0) ? app_infect() : app_dna_color();
        app_circle(bubbles[i].x, bubbles[i].y, 16 * (0.5f + 0.5f * bubbles[i].life / 4.0f), col);
    }

    /* Bottom HUD. */
    app_rect(0, h - 110, w, 110, 0, app_panel());
    app_rect(30, h - 95, 200, 40, 10, app_primary());
    app_center(130, h - 75, "Болезнь", 0.5f, app_onprimary());
    char inf[64];
    snprintf(inf, sizeof(inf), "Заражено: %.0f млн   Мёртвых: %.0f млн", game_infected / 1e6f, game_dead / 1e6f);
    app_center(w * 0.5f, h - 75, inf, 0.45f, app_fg());
    char cure[32];
    snprintf(cure, sizeof(cure), "Лекарство: %.0f%%", game_cure);
    app_text(w - 260, h - 75, cure, 0.45f, app_cure_color());

    /* Speed indicator. */
    const char *sp = (game_speed == SPEED_PAUSED) ? "⏸" : (game_speed == SPEED_NORMAL) ? "1x" : (game_speed == SPEED_FAST) ? "2x" : "3x";
    app_text(w - 120, h - 95, sp, 0.5f, app_fg());
}

static void draw_disease(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());
    app_rect(0, 0, w, 70, 0, app_panel());
    app_center(w * 0.5f, 38, "Болезнь", 0.6f, app_primary());

    /* Tabs. */
    const char *tabs[4] = { "Болезнь", "Пути передачи", "Симптомы", "Умения" };
    float tw = (w - 120) * 0.22f;
    for (int t = 0; t < 4; t++) {
        float tx = 60 + t * (tw + 20);
        int active = 1; /* all tabs visible for now */
        app_rect(tx, 110, tw, 44, 10, active ? app_card() : app_gray(180));
        app_center(tx + tw * 0.5f, 132, tabs[t], 0.42f, app_fg());
    }

    /* Content: stats panel. */
    float px = 60, py = 180, pw = w - 120, ph = h - 300;
    app_rect(px, py, pw, ph, 14, app_panel());
    app_text(px + 20, py + 24, "Характеристики патогена", 0.5f, app_fg());
    char buf[64];
    snprintf(buf, sizeof(buf), "Заразность: %.2f", game_infectivity);
    app_text(px + 20, py + 60, buf, 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "Тяжесть: %.2f", game_severity);
    app_text(px + 20, py + 95, buf, 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "Летальность: %.2f", game_lethality);
    app_text(px + 20, py + 130, buf, 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "ДНК: %d", (int)game_dna);
    app_text(px + 20, py + 165, buf, 0.5f, app_dna_color());

    /* Back. */
    app_rect(60, h - 85, 140, 50, 10, app_mix(app_primary(), app_gray(60), 0.5f));
    app_center(130, h - 60, "Назад", 0.5f, app_onprimary());
}

static void draw_game_over(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());
    if (game_won) {
        app_center(w * 0.5f, h * 0.42f, "ПОБЕДА", 1.2f, app_infect());
        app_center(w * 0.5f, h * 0.52f, "Весь мир заражён и вымер.", 0.5f, app_fg());
    } else {
        app_center(w * 0.5f, h * 0.42f, "ПОРАЖЕНИЕ", 1.0f, app_cure_color());
        app_center(w * 0.5f, h * 0.52f, "Лекарство разработано до конца.", 0.5f, app_fg());
    }
    app_rect(w * 0.25f, h * 0.70f, w * 0.5f, 80, 20, app_primary());
    app_center(w * 0.5f, h * 0.70f + 40, "Играть снова", 0.6f, app_onprimary());
}

static void app_draw(void) {
    float w, h; app_virtual_size(&w, &h);
    if (game_screen == SCR_MAP) {
        draw_top_bar(w);
        draw_map(w, h);
    } else if (game_screen == SCR_DISEASE) {
        draw_disease(w, h);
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
static void bubble_update(float dt);
static void bubble_spawn(float x, float y, int kind);
