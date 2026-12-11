/* Enjoer Plague — horizontal strategy in the style of Plague Inc.
 * Infect the whole world, evolve symptoms, two game modes. Landscape orientation. */

/* Forward declarations for lifecycle.inc hooks (defined below). */
static void app_reset(void);
static void app_update(void);
static void app_draw(void);
static int app_back(void);
static void app_touch(float px, float py, int action, int id);

/* Game screens. */
enum { SCR_LOBBY, SCR_WORLD, SCR_SYMPTOMS, SCR_GAME_OVER };

/* Game modes. */
enum { MODE_CAMPAIGN, MODE_QUICK };

/* Regions of the world. */
enum { REG_NAMERICA, REG_SAMERICA, REG_EUROPE, REG_ASIA, REG_AFRICA, REG_AUSTRALIA, REG_REGIONS };

static int game_screen, game_mode, game_running, game_won, game_lost;
static int game_landscape;
static float game_scroll_x, game_scroll_y, game_scroll_vel_x, game_scroll_vel_y;
static float game_dna, game_dna_total, game_infected, game_dead, game_cure;
static float game_day, game_time;
static float game_infectivity, game_severity, game_lethality;
static int game_region_infected[REG_REGIONS];
static int game_region_pop[REG_REGIONS];
static float game_region_infection[REG_REGIONS];
static int game_region_border_closed[REG_REGIONS];
static int game_symptom_owned[16];
static int game_symptom_unlocked[16];
static int game_selected_symptom;
static const char *region_names[] = {
    "Северная Америка", "Южная Америка", "Европа", "Азия", "Африка", "Австралия"
};
static const char *symptom_names[] = {
    "Кашель", "Жар", "Тошнота", "Бессонница", "Паралич", "Кома",
    "Отказ органов", "Смерть", "Высыпания", "Кашель крови", "Отек легких", "Сепсис",
    "Кома II", "Бред", "Слепота", "Глухота"
};
static const int symptom_cost[] = { 2, 3, 2, 4, 6, 8, 12, 20, 3, 6, 10, 16, 10, 8, 6, 4 };
static const float symptom_infect[] = { 0.08f, 0.02f, 0.05f, 0.0f, -0.02f, -0.05f, -0.08f, -0.10f, 0.04f, 0.06f, 0.03f, 0.02f, 0.0f, -0.01f, -0.02f, -0.01f };
static const float symptom_sever[] = { 0.03f, 0.08f, 0.04f, 0.02f, 0.06f, 0.10f, 0.14f, 0.20f, 0.02f, 0.05f, 0.07f, 0.06f, 0.08f, 0.04f, 0.02f, 0.01f };
static const float symptom_letha[] = { 0.0f, 0.01f, 0.0f, 0.0f, 0.05f, 0.10f, 0.20f, 0.40f, 0.0f, 0.04f, 0.08f, 0.12f, 0.05f, 0.02f, 0.0f, 0.0f };
static const int symptom_unlock[] = { 0, 0, 0, 5, 10, 15, 25, 40, 0, 0, 0, 0, 0, 0, 0, 0 }; /* day to unlock in campaign */

static float app_scale(void) { return fmaxf(0.1f, fminf(screen_w / 1280.0f, screen_h / 720.0f)); }
static float app_left(void) { return (screen_w - 1280.0f * app_scale()) * 0.5f; }
static float app_top(void) { return (screen_h - 720.0f * app_scale()) * 0.5f; }
static float app_width(void) { return 1280.0f; }
static float app_height(void) { return 720.0f; }

static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v << 8) | (v << 16); }
static uint32_t app_mix(uint32_t a, uint32_t b, float t) {
    unsigned r = (unsigned)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t + 0.5f);
    unsigned g = (unsigned)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t + 0.5f);
    unsigned bl = (unsigned)((a & 255) * (1 - t) + (b & 255) * t + 0.5f);
    return 0xff000000u | (r << 16) | (g << 8) | bl;
}
static uint32_t app_surface(void) { return app_mix(app_gray(240), app_gray(25), 1.0f); }
static uint32_t app_panel(void) { return app_gray(230); }
static uint32_t app_fg(void) { return app_gray(30); }
static uint32_t app_muted(void) { return app_gray(100); }
static uint32_t app_primary(void) { return 0xff6750a4u; }
static uint32_t app_onprimary(void) { return 0xffffffffu; }
static uint32_t app_infect_color(void) { return 0xffff3b30u; } /* red for infection */
static uint32_t app_cure_color(void) { return 0xff34c759u; } /* green for cure */
static uint32_t app_dna_color(void) { return 0xffaf52deu; } /* purple for DNA */

static void app_text(float x, float y, const char *str, float size, uint32_t c) {
    float s = app_scale();
    text_scaled_color(str, app_left() + x * s, app_top() + (y + 3) * s, c, size * s);
}
static void app_center(float x, float y, const char *str, float size, uint32_t c) {
    app_text(x - text_ink_width(str) * size * 0.5f, y, str, size, c);
}
static void app_rect(float x, float y, float w, float h, float r, uint32_t c) {
    float s = app_scale();
    roundrect(app_left() + x * s, app_top() + y * s, w * s, h * s, r * s, c);
}

/* Region positions on the simplified world map (x, y, radius). */
static float region_pos[REG_REGIONS][3] = {
    { 220, 180, 40 },   /* North America */
    { 220, 340, 35 },   /* South America */
    { 480, 180, 38 },   /* Europe */
    { 700, 220, 50 },   /* Asia */
    { 480, 380, 45 },   /* Africa */
    { 960, 300, 30 },   /* Australia */
};

static void app_reset(void) {
    game_screen = SCR_LOBBY;
    game_mode = MODE_CAMPAIGN;
    game_running = 0;
    game_won = 0;
    game_lost = 0;
    game_landscape = 1;
    game_scroll_x = 0; game_scroll_y = 0;
    game_scroll_vel_x = 0; game_scroll_vel_y = 0;
    game_dna = 50; game_dna_total = 50;
    game_infected = 1; game_dead = 0; game_cure = 0;
    game_day = 1; game_time = 0;
    game_infectivity = 0.5f; game_severity = 0.1f; game_lethality = 0.05f;
    for (int i = 0; i < REG_REGIONS; i++) {
        game_region_infected[i] = 0;
        game_region_pop[i] = (i == REG_NAMERICA) ? 370 : (i == REG_SAMERICA) ? 430 :
                             (i == REG_EUROPE) ? 750 : (i == REG_ASIA) ? 4600 :
                             (i == REG_AFRICA) ? 1300 : 25;
        game_region_infection[i] = 0;
        game_region_border_closed[i] = 0;
    }
    for (int i = 0; i < 16; i++) {
        game_symptom_owned[i] = 0;
        game_symptom_unlocked[i] = (game_mode == MODE_QUICK) ? 1 : (symptom_unlock[i] <= 0 ? 1 : 0);
    }
    game_selected_symptom = -1;
}

static void region_populate(void) {
    /* Seed patient zero in North America. */
    game_region_infected[REG_NAMERICA] = 1;
    game_region_infection[REG_NAMERICA] = 0.001f;
}

static void game_start(void) {
    game_screen = SCR_WORLD;
    game_running = 1;
    game_won = 0;
    game_lost = 0;
    game_dna = (game_mode == MODE_QUICK) ? 200 : 50;
    game_dna_total = game_dna;
    game_infected = 1; game_dead = 0; game_cure = 0;
    game_day = 1; game_time = 0;
    for (int i = 0; i < REG_REGIONS; i++) {
        game_region_infected[i] = 0;
        game_region_infection[i] = 0;
        game_region_border_closed[i] = 0;
    }
    region_populate();
    for (int i = 0; i < 16; i++) {
        game_symptom_owned[i] = 0;
        game_symptom_unlocked[i] = (game_mode == MODE_QUICK) ? 1 : (symptom_unlock[i] <= 0 ? 1 : 0);
    }
    game_selected_symptom = -1;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void game_update_stats(void) {
    /* Recompute global stats from owned symptoms. */
    game_infectivity = 0.5f; game_severity = 0.1f; game_lethality = 0.05f;
    for (int i = 0; i < 16; i++) {
        if (!game_symptom_owned[i]) continue;
        game_infectivity += symptom_infect[i];
        game_severity += symptom_sever[i];
        game_lethality += symptom_letha[i];
    }
    game_infectivity = clampf(game_infectivity, 0.01f, 2.0f);
    game_severity = clampf(game_severity, 0.0f, 1.0f);
    game_lethality = clampf(game_lethality, 0.0f, 0.9f);
}

static void game_simulate(float dt) {
    if (!game_running) return;
    game_time += dt;
    if (game_time >= 1.0f) {
        game_time -= 1.0f;
        game_day += 1;
        game_dna += 1; /* passive DNA generation */
        game_dna_total += 1;

        /* Cure progresses faster with higher severity. */
        game_cure += 0.15f * (1.0f + game_severity);
        if (game_cure > 100.0f) game_cure = 100.0f;

        /* Unlock symptoms by day in campaign mode. */
        if (game_mode == MODE_CAMPAIGN) {
            for (int i = 0; i < 16; i++) {
                if (!game_symptom_unlocked[i] && symptom_unlock[i] > 0 && (int)game_day >= symptom_unlock[i])
                    game_symptom_unlocked[i] = 1;
            }
        }

        /* Spread infection between regions. */
        float total_infected = 0;
        for (int i = 0; i < REG_REGIONS; i++) total_infected += game_region_infection[i];

        for (int i = 0; i < REG_REGIONS; i++) {
            if (game_region_border_closed[i]) continue;
            float base_spread = game_infectivity * 0.05f * dt * 60.0f;
            /* Spread from already infected regions. */
            for (int j = 0; j < REG_REGIONS; j++) {
                if (i == j || game_region_infection[j] <= 0) continue;
                float dist = sqrtf((region_pos[i][0]-region_pos[j][0])*(region_pos[i][0]-region_pos[j][0]) +
                                   (region_pos[i][1]-region_pos[j][1])*(region_pos[i][1]-region_pos[j][1]));
                float chance = game_region_infection[j] * base_spread * (1.0f / (1.0f + dist * 0.005f));
                game_region_infection[i] += chance;
            }
            /* Local growth. */
            game_region_infection[i] += game_region_infection[i] * game_infectivity * 0.1f;
            if (game_region_infection[i] > 1.0f) game_region_infection[i] = 1.0f;
            if (game_region_infection[i] > 0.001f) game_region_infected[i] = 1;
        }

        /* Severity triggers border closures. */
        for (int i = 0; i < REG_REGIONS; i++) {
            if (!game_region_border_closed[i] && game_region_infection[i] > 0.3f) {
                if (game_severity > 0.4f && (int)(game_day * 7.0f) % 3 == 0)
                    game_region_border_closed[i] = 1;
            }
        }

        /* Deaths. */
        float new_dead = 0;
        for (int i = 0; i < REG_REGIONS; i++) {
            new_dead += game_region_infection[i] * game_region_pop[i] * game_lethality * 0.001f;
        }
        game_dead += new_dead;
        if (game_dead < 0) game_dead = 0;

        /* Total infected. */
        game_infected = 0;
        for (int i = 0; i < REG_REGIONS; i++)
            game_infected += game_region_infection[i] * game_region_pop[i];

        /* Win condition: all regions infected. */
        int all_infected = 1;
        for (int i = 0; i < REG_REGIONS; i++) {
            if (game_region_infection[i] < 0.01f) { all_infected = 0; break; }
        }
        if (all_infected && game_dead > game_infected * 0.5f) { game_won = 1; game_running = 0; game_screen = SCR_GAME_OVER; }

        /* Lose condition: cure reaches 100%. */
        if (game_cure >= 100.0f) { game_lost = 1; game_running = 0; game_screen = SCR_GAME_OVER; }
    }
}

static void app_update(void) {
    float step = (float)fminf(dt, 0.05);
    game_simulate(step);
    game_update_stats();

    /* Scroll inertia. */
    game_scroll_x += game_scroll_vel_x * step;
    game_scroll_y += game_scroll_vel_y * step;
    game_scroll_vel_x *= powf(0.2f, step);
    game_scroll_vel_y *= powf(0.2f, step);
}

static void app_touch(float px, float py, int action, int id) { (void)id;
    float s = app_scale();
    float x = (px - app_left()) / s - game_scroll_x;
    float y = (py - app_top()) / s - game_scroll_y;
    float w = app_width(), h = app_height();

    if (action == 0) {
        game_scroll_vel_x = 0; game_scroll_vel_y = 0;
    } else if (action == 2) {
        /* Drag scrolling on world map. */
        (void)x; (void)y;
    } else if (action == 1) {
        if (game_screen == SCR_LOBBY) {
            /* Mode buttons. */
            float bx = w * 0.25f, by = h * 0.45f, bw = w * 0.5f, bh = 70;
            if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
                game_mode = MODE_CAMPAIGN; game_start();
            }
            by += bh + 20;
            if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
                game_mode = MODE_QUICK; game_start();
            }
        } else if (game_screen == SCR_WORLD) {
            /* Region taps: show details / earn DNA. */
            for (int i = 0; i < REG_REGIONS; i++) {
                float dx = x - region_pos[i][0], dy = y - region_pos[i][1];
                if (dx*dx + dy*dy < region_pos[i][2]*region_pos[i][2]) {
                    if (game_region_infected[i]) game_dna += 5;
                    game_selected_symptom = -1;
                    break;
                }
            }
            /* Symptom button on side panel. */
            float spx = w - 260, spy = h * 0.45f, spw = 220, sph = 60;
            if (x >= spx && x < spx + spw && y >= spy && y < spy + sph) {
                game_screen = SCR_SYMPTOMS;
            }
        } else if (game_screen == SCR_SYMPTOMS) {
            /* Symptom grid taps. */
            float sx = 60, sy = 180, cell = 220;
            int idx = -1;
            for (int r = 0; r < 4 && idx < 0; r++) {
                for (int c = 0; c < 4 && idx < 0; c++) {
                    int si = r * 4 + c;
                    if (si >= 16) break;
                    float bx = sx + c * cell, by = sy + r * cell;
                    if (x >= bx && x < bx + cell - 20 && y >= by && y < by + cell - 20) {
                        idx = si;
                    }
                }
            }
            if (idx >= 0) {
                if (game_symptom_unlocked[idx] && !game_symptom_owned[idx] && game_dna >= symptom_cost[idx]) {
                    game_symptom_owned[idx] = 1;
                    game_dna -= symptom_cost[idx];
                    game_update_stats();
                }
                game_selected_symptom = idx;
            }
            /* Back button. */
            float bx = 60, by = h - 100, bw = 140, bh = 50;
            if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
                game_screen = SCR_WORLD;
            }
        } else if (game_screen == SCR_GAME_OVER) {
            /* Restart. */
            float bx = w * 0.25f, by = h * 0.72f, bw = w * 0.5f, bh = 70;
            if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
                app_reset();
            }
        }
    }
}

static int app_back(void) {
    if (game_screen == SCR_SYMPTOMS) { game_screen = SCR_WORLD; return 1; }
    if (game_screen == SCR_LOBBY) return 0;
    return 0;
}

static void draw_panel(float x, float y, float w, float h) {
    app_rect(x, y, w, h, 12, app_panel());
}

static void plague_draw_lobby(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());
    app_center(w * 0.5f, h * 0.25f, "Enjoer Plague", 1.2f, app_primary());
    app_center(w * 0.5f, h * 0.34f, "Зарази мир.", 0.6f, app_fg());
    app_center(w * 0.5f, h * 0.40f, "Два режима, симптомы, лобби.", 0.45f, app_muted());

    float bx = w * 0.25f, bw = w * 0.5f, bh = 70;
    app_rect(bx, h * 0.52f, bw, bh, 20, app_primary());
    app_center(bx + bw * 0.5f, h * 0.52f + bh * 0.5f + 6, "Кампания", 0.6f, app_onprimary());

    app_rect(bx, h * 0.52f + bh + 25, bw, bh, 20, app_mix(app_primary(), app_gray(60), 0.5f));
    app_center(bx + bw * 0.5f, h * 0.52f + bh + 25 + bh * 0.5f + 6, "Быстрая игра", 0.6f, app_onprimary());

    app_text(20, h - 40, "Режим: ", 0.45f, app_muted());
    app_text(90, h - 40, game_mode == MODE_CAMPAIGN ? "Кампания" : "Быстрая игра", 0.45f, app_fg());
}

static void plague_draw_world(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());

    /* Map background: oceans. */
    app_rect(0, 0, w * 0.72f, h, 0, app_mix(app_gray(235), app_gray(40), 0.5f));

    /* Continents as simple blobs. */
    float cont[6][4] = {
        { 160, 120, 140, 120 }, { 160, 260, 120, 120 }, /* N. America, S. America */
        { 400, 120, 120, 110 },                            /* Europe */
        { 580, 140, 180, 140 },                            /* Asia */
        { 400, 280, 140, 140 },                            /* Africa */
        { 880, 240, 100, 100 },                            /* Australia */
    };
    for (int i = 0; i < 6; i++) {
        float infected = (i < REG_REGIONS) ? game_region_infection[i] : 0;
        uint32_t col = app_mix(app_gray(140), app_infect_color(), clampf(infected * 3.0f, 0, 1));
        app_rect(cont[i][0], cont[i][1], cont[i][2], cont[i][3], 20, col);
    }

    /* Region nodes. */
    for (int i = 0; i < REG_REGIONS; i++) {
        float infected = game_region_infection[i];
        float r = region_pos[i][2] * (0.7f + 0.6f * infected);
        uint32_t col = app_mix(app_gray(180), app_infect_color(), clampf(infected * 4.0f, 0, 1));
        app_rect(region_pos[i][0] - r, region_pos[i][1] - r, r * 2, r * 2, r * 0.5f, col);
        app_center(region_pos[i][0], region_pos[i][1] - r - 22, region_names[i], 0.42f, app_fg());
        char buf[32];
        snprintf(buf, sizeof(buf), "%.0f%%", infected * 100.0f);
        app_center(region_pos[i][0], region_pos[i][1] + r + 8, buf, 0.40f, game_region_infected[i] ? app_infect_color() : app_muted());
        if (game_region_border_closed[i]) {
            app_text(region_pos[i][0] - r + 6, region_pos[i][1] - r + 6, "ГРАНИЦА ЗАКРЫТА", 0.34f, 0xffff0000u);
        }
    }

    /* Stats panel on right. */
    float px = w * 0.72f + 20, pw = w * 0.28f - 40;
    draw_panel(px, 40, pw, h - 80);
    app_text(px + 20, 70, "Статус", 0.6f, app_primary());
    char buf[64];
    snprintf(buf, sizeof(buf), "День: %.0f", game_day);
    app_text(px + 20, 110, buf, 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "Заражено: %.0f млн", game_infected / 1e6f);
    app_text(px + 20, 145, buf, 0.45f, app_infect_color());
    snprintf(buf, sizeof(buf), "Погибло: %.0f млн", game_dead / 1e6f);
    app_text(px + 20, 180, buf, 0.45f, game_lethality > 0.3f ? 0xffff3b30u : app_fg());
    snprintf(buf, sizeof(buf), "Лекарство: %.0f%%", game_cure);
    app_text(px + 20, 215, buf, 0.45f, app_cure_color());

    app_text(px + 20, 260, "ДНК:", 0.5f, app_dna_color());
    snprintf(buf, sizeof(buf), "%d", (int)game_dna);
    app_text(px + 20, 295, buf, 0.7f, app_dna_color());

    app_text(px + 20, 350, "Заразность:", 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "%.2f", game_infectivity);
    app_text(px + 20, 380, buf, 0.45f, app_fg());
    app_text(px + 20, 410, "Тяжесть:", 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "%.2f", game_severity);
    app_text(px + 20, 440, buf, 0.45f, app_fg());
    app_text(px + 20, 470, "Летальность:", 0.45f, app_fg());
    snprintf(buf, sizeof(buf), "%.2f", game_lethality);
    app_text(px + 20, 500, buf, 0.45f, app_fg());

    /* Symptoms button. */
    app_rect(w - 260, h * 0.45f, 220, 60, 16, app_primary());
    app_center(w - 150, h * 0.45f + 30 + 4, "Симптомы", 0.55f, app_onprimary());

    if (game_won) {
        app_rect(w * 0.5f - 200, h * 0.5f - 80, 400, 160, 20, app_panel());
        app_center(w * 0.5f, h * 0.5f - 20, "ПОБЕДА! Мир заражён.", 0.7f, app_infect_color());
    } else if (game_lost) {
        app_rect(w * 0.5f - 200, h * 0.5f - 80, 400, 160, 20, app_panel());
        app_center(w * 0.5f, h * 0.5f - 20, "ПОРАЖЕНИЕ. Лекарство найдено.", 0.6f, app_cure_color());
    }
}

static void plague_draw_symptoms(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());
    app_center(w * 0.5f, 40, "Симптомы", 0.7f, app_primary());

    char buf[64];
    snprintf(buf, sizeof(buf), "ДНК: %d", (int)game_dna);
    app_center(w * 0.5f, 90, buf, 0.55f, app_dna_color());

    float sx = 60, sy = 160, cell = 220;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int si = r * 4 + c;
            if (si >= 16) break;
            float bx = sx + c * cell, by = sy + r * cell;
            int owned = game_symptom_owned[si];
            int unlocked = game_symptom_unlocked[si];
            int affordable = unlocked && !owned && game_dna >= symptom_cost[si];
            uint32_t bg = owned ? app_primary() : (unlocked ? app_panel() : app_mix(app_panel(), app_gray(60), 0.5f));
            uint32_t fg = owned ? app_onprimary() : (affordable ? app_primary() : app_muted());
            app_rect(bx, by, cell - 20, cell - 20, 14, bg);
            app_center(bx + (cell - 20) * 0.5f, by + (cell - 20) * 0.42f, symptom_names[si], 0.42f, fg);
            snprintf(buf, sizeof(buf), "%d DNA", symptom_cost[si]);
            app_center(bx + (cell - 20) * 0.5f, by + (cell - 20) * 0.62f, buf, 0.35f, fg);
            if (!unlocked) {
                snprintf(buf, sizeof(buf), "день %d", symptom_unlock[si]);
                app_center(bx + (cell - 20) * 0.5f, by + (cell - 20) * 0.80f, buf, 0.32f, app_muted());
            }
            if (game_selected_symptom == si) {
                app_rect(bx - 6, by - 6, cell - 8, cell - 8, 18, app_dna_color());
                app_rect(bx + 2, by + 2, cell - 24, cell - 24, 10, bg);
            }
        }
    }

    /* Details of selected symptom. */
    if (game_selected_symptom >= 0) {
        int si = game_selected_symptom;
        float dx = w - 340, dy = 160, dw = 280, dh = 360;
        draw_panel(dx, dy, dw, dh);
        app_text(dx + 20, dy + 25, symptom_names[si], 0.6f, app_fg());
        snprintf(buf, sizeof(buf), "Стоимость: %d DNA", symptom_cost[si]);
        app_text(dx + 20, dy + 60, buf, 0.42f, app_dna_color());
        snprintf(buf, sizeof(buf), "Заразность: %+.2f", symptom_infect[si]);
        app_text(dx + 20, dy + 90, buf, 0.40f, app_infect_color());
        snprintf(buf, sizeof(buf), "Тяжесть: %+.2f", symptom_sever[si]);
        app_text(dx + 20, dy + 115, buf, 0.40f, game_severity > 0.3f ? 0xffffa500u : app_fg());
        snprintf(buf, sizeof(buf), "Летальность: %+.2f", symptom_letha[si]);
        app_text(dx + 20, dy + 140, buf, 0.40f, game_lethality > 0.5f ? 0xffff0000u : app_fg());
        int unlocked = game_symptom_unlocked[si];
        int owned = game_symptom_owned[si];
        app_text(dx + 20, dy + 175, owned ? "Приобретено" : (unlocked ? "Доступно" : "Закрыто"), 0.42f,
                 owned ? app_primary() : (unlocked ? app_cure_color() : app_muted()));
    }

    /* Back button. */
    app_rect(60, h - 90, 140, 50, 12, app_mix(app_primary(), app_gray(60), 0.5f));
    app_center(130, h - 90 + 25 + 4, "Назад", 0.5f, app_onprimary());
}

static void plague_draw_game_over(float w, float h) {
    app_rect(0, 0, w, h, 0, app_surface());
    if (game_won) {
        app_center(w * 0.5f, h * 0.4f, "ПОБЕДА", 1.4f, app_infect_color());
        app_center(w * 0.5f, h * 0.5f, "Весь мир заражён.", 0.6f, app_fg());
    } else {
        app_center(w * 0.5f, h * 0.4f, "ПОРАЖЕНИЕ", 1.2f, app_cure_color());
        app_center(w * 0.5f, h * 0.5f, "Лекарство разработано до всеобщего заражения.", 0.5f, app_fg());
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "Заражено: %.0f млн   Погибло: %.0f млн", game_infected / 1e6f, game_dead / 1e6f);
    app_center(w * 0.5f, h * 0.60f, buf, 0.5f, app_muted());
    float bx = w * 0.25f, bw = w * 0.5f, bh = 70;
    app_rect(bx, h * 0.72f, bw, bh, 20, app_primary());
    app_center(bx + bw * 0.5f, h * 0.72f + bh * 0.5f + 6, "Играть снова", 0.6f, app_onprimary());
}

static void app_draw(void) {
    float w = app_width(), h = app_height();
    if (game_screen == SCR_LOBBY) plague_draw_lobby(w, h);
    else if (game_screen == SCR_WORLD) plague_draw_world(w, h);
    else if (game_screen == SCR_SYMPTOMS) plague_draw_symptoms(w, h);
    else plague_draw_game_over(w, h);
}
