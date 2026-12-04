static double winter_theme_on(void) {
    /* Online New Year is available to every account. An explicit theme choice
     * affects the visuals only; offline flags fall back to ordinary. */
    if (active_theme_mode() != 1) {
        return 0;
    }
    return seasonal_content_allowed();
}

static const char *arena_ground_tex(void) {
    if (winter_theme_on() == 1 && snow_tex_ok == 1) {
        return SNOW_TEX;
    }
    return GRASS;
}

static double arena_ground_rgb(void) {
    if (winter_theme_on() == 1 && snow_tex_ok == 1) {
        return snow_ground_rgb;
    }
    return grass_ground_rgb;
}

/* Enjoer horror corridor.
 * The old grass arena is gone: the battle is fought inside a dark
 * pseudo-3D corridor. There is no polygon rasteriser in the engine, so the
 * depth is faked with converging strips, lines and light pools around a
 * vanishing point that parallaxes with the camera and the player. The same
 * view is reused behind the menus (draw_corridor_lobby) so the whole game
 * lives in the corridor. All drawing is procedural: no textures needed. */

#define CORRIDOR_SEGMENTS 6
#define CORRIDOR_LIGHTS 4
#define CORRIDOR_DUST 20

static uint32_t corridor_color(double alpha, uint32_t rgb) {
    unsigned ai = (unsigned)(int)(alpha + 0.5);
    if (ai > 255) {
        ai = 255;
    }
    return (((uint32_t)ai) << 24) | (rgb & 0x00FFFFFFu);
}

static double corridor_light_level(double index) {
    double level = corridor_flicker;
    /* One lamp is dying: it stutters and drops out in short bursts. */
    if (index == 2) {
        double step = floor(corridor_t * 7.0 + index * 3.0);
        double h = hash01(step * 17.0 + 5.0);
        if (h > 0.82) {
            level = level * 0.25;
        } else if (h > 0.6) {
            level = level * 0.6;
        }
    }
    return clamp(level, 0.12, 1.0);
}

static uint32_t corridor_lamp_rgb(void) {
    if (winter_theme_on() == 1) {
        return 0xBFD9FFu;
    }
    return 0xFFD9A0u;
}

/* View-space position of ceiling lamp `index` (0..CORRIDOR_LIGHTS-1). */
static void corridor_lamp_view(double index, double *sx, double *sy) {
    double scroll = corridor_scroll;
    double vx = screen_w * 0.5;
    double t = index / (CORRIDOR_SEGMENTS - 1.0);
    double persp = 1.0 - t * t * 0.82;
    if (player != NULL) {
        scroll += player->x * 0.35 + player->y * 0.22;
        vx += clamp((player->x - battle_world_center_x()) * 0.12, -screen_w * 0.14, screen_w * 0.14);
    }
    *sx = vx + (hash01(floor(scroll / 130.0 + index * 0.37) * 13.0 + 1.0) - 0.5) * screen_w * 0.30 * persp;
    *sy = screen_h * (0.30 - 0.16 * t);
}

/* Realistic cast shadow: the nearest corridor lamp throws the fighter's
 * shadow away from itself. Longer and softer when the lamp is near, darker
 * when the lamp burns bright. Outputs are in world pixels. */
static void corridor_shadow_offset(double wx, double wy, double *ox, double *oy, double *stretch, double *dark) {
    double fx = wx - battle_camera_x;
    double fy = wy - battle_camera_y;
    double best = 1e18;
    double lx = screen_w * 0.5;
    double ly = screen_h * 0.30;
    double k = 0;
    double best_lamp = 0;
    while (k < CORRIDOR_LIGHTS) {
        double sx = 0;
        double sy = 0;
        double dx = 0;
        double dy = 0;
        double d = 0;
        corridor_lamp_view(k, &sx, &sy);
        dx = fx - sx;
        dy = fy - sy;
        d = dx * dx + dy * dy;
        if (d < best) {
            best = d;
            lx = sx;
            ly = sy;
            best_lamp = k;
        }
        k = k + 1;
    }
    {
        double dist = sqrt(best);
        double dx = fx - lx;
        double dy = fy - ly;
        double len = 0;
        double inv = 0;
        if (dist < 1.0) {
            dist = 1.0;
        }
        /* Inverse-square-ish falloff: near lamps cast short hard shadows,
         * far lamps stretch long soft ones. */
        len = clamp(9000.0 / (dist + 90.0), 8.0, 52.0);
        inv = len / dist;
        *ox = dx * inv;
        *oy = dy * inv;
        *stretch = len / 24.0;
        *dark = corridor_light_level(best_lamp) * clamp(1.25 - dist / 520.0, 0.25, 1.0);
    }
}

static void corridor_glow(double x, double y, double radius, double level, uint32_t rgb) {
    double steps = 6;
    double i = 0;
    while (i < steps) {
        double t = 1.0 - i / steps;
        double r = radius * (0.25 + 0.75 * t);
        double a = 34.0 * t * t * level;
        if (a >= 1.0) {
            circle(x, y, r, corridor_color(a, rgb));
        }
        i = i + 1;
    }
}

/* One corridor view. (ox, oy) is the view origin in world coordinates:
 * battle_camera_x/y in a fight, 0/0 behind the menus. */
static void draw_corridor_view(double ox, double oy, double scroll, double segments) {
    double sw = screen_w;
    double sh = screen_h;
    double vx = 0;
    double vy = 0;
    double i = 0;
    double lamp_rgb = 0;
    if (sw <= 0 || sh <= 0) {
        return;
    }
    lamp_rgb = corridor_lamp_rgb();
    /* Vanishing point: screen centre plus a little parallax so the corridor
     * turns as the player strafes. */
    vx = ox + sw * 0.5;
    vy = oy + sh * 0.46;
    if (player != NULL) {
        vx = vx + clamp((player->x - battle_world_center_x()) * 0.12, -sw * 0.14, sw * 0.14);
        vy = vy + clamp((player->y - battle_world_center_y()) * 0.10, -sh * 0.10, sh * 0.10);
    }
    /* Base darkness the whole corridor sits in. */
    rect(ox, oy, sw, sh, 0xFF0B0C10u);
    /* Ceiling: horizontal bands shrinking toward the vanishing point. */
    {
        double bands = 5;
        double b = 0;
        while (b < bands) {
            double t0 = b / bands;
            double t1 = (b + 1) / bands;
            double y0 = oy + (vy - oy) * t0 * t0;
            double y1 = oy + (vy - oy) * t1 * t1;
            double w0 = sw * (1.0 - 0.86 * t0);
            double w1 = sw * (1.0 - 0.86 * t1);
            double shade = 26.0 - 12.0 * t0;
            uint32_t c = corridor_color(255, ((uint32_t)(shade + 6) << 16) | ((uint32_t)(shade + 7) << 8) |
                                       (uint32_t)(shade + 12));
            rect(vx - w0 * 0.5, y0, w0, y1 - y0 + 1, c);
            rect(vx - w1 * 0.5, y1, w1, 1, corridor_color(120, 0x05060A));
            b = b + 1;
        }
    }
    /* Floor: bands widening toward the viewer, with converging tile seams. */
    {
        double bands = 6;
        double b = 0;
        while (b < bands) {
            double t0 = b / bands;
            double t1 = (b + 1) / bands;
            double y0 = vy + (oy + sh - vy) * t0 * t0;
            double y1 = vy + (oy + sh - vy) * t1 * t1;
            double w0 = sw * (0.14 + 0.86 * t0);
            double w1 = sw * (0.14 + 0.86 * t1);
            double shade = 20.0 + 14.0 * t0;
            uint32_t c = corridor_color(255, ((uint32_t)(shade + 4) << 16) | ((uint32_t)(shade + 5) << 8) |
                                       (uint32_t)(shade + 9));
            rect(vx - w0 * 0.5, y0, w0, y1 - y0 + 1, c);
            rect(vx - w1 * 0.5, y1, w1, 1, corridor_color(140, 0x04050A));
            b = b + 1;
        }
        /* Converging seams from the near edge to the vanishing point. */
        {
            double s = -2;
            while (s <= 2) {
                double bx = vx + s * sw * 0.24;
                line(bx, oy + sh, vx + s * sw * 0.02, vy, 1.5, corridor_color(90, 0x000000));
                s = s + 1;
            }
        }
    }
    /* Side walls: dark panels with seams converging to the vanishing point. */
    {
        double s = 0;
        while (s < 3) {
            double t = s / 3.0;
            double x0 = ox + sw * 0.02 * t;
            double x1 = ox + sw * 0.02 * (t + 0.34);
            double shade = 30.0 - 14.0 * t;
            uint32_t c = corridor_color(255, ((uint32_t)(shade + 5) << 16) | ((uint32_t)(shade + 6) << 8) |
                                       (uint32_t)(shade + 11));
            rect(x0, oy, x1 - x0 + 1, sh, c);
            rect(ox + sw - (x1 - x0) - sw * 0.02 * t, oy, x1 - x0 + 1, sh, c);
            s = s + 1;
        }
        line(ox, oy + sh * 0.12, vx, vy, 2.0, corridor_color(110, 0x000000));
        line(ox + sw, oy + sh * 0.12, vx, vy, 2.0, corridor_color(110, 0x000000));
        line(ox, oy + sh * 0.88, vx, vy, 2.0, corridor_color(110, 0x000000));
        line(ox + sw, oy + sh * 0.88, vx, vy, 2.0, corridor_color(110, 0x000000));
    }
    /* Depth segments: lamps, doors, pipes and blood, scrolling with the
     * player so walking actually moves down the corridor. */
    i = 0;
    while (i < segments) {
        double t = i / (segments - 1.0);
        double persp = 1.0 - t * t * 0.82;
        double seg = floor((scroll / 130.0) + i * 0.37);
        double h1 = hash01(seg * 13.0 + 1.0);
        double h2 = hash01(seg * 29.0 + 2.0);
        double h3 = hash01(seg * 47.0 + 3.0);
        double lx = vx + (h1 - 0.5) * sw * 0.30 * persp;
        double ly = oy + sh * (0.30 - 0.16 * t);
        double level = corridor_light_level(i);
        double lamp_w = 46.0 * persp + 6.0;
        double lamp_h = 7.0 * persp + 2.0;
        /* Lamp fixture + halo + pool of light on the floor below it. */
        rect(lx - lamp_w * 0.5, ly, lamp_w, lamp_h, corridor_color(200 + 55 * level, lamp_rgb));
        corridor_glow(lx, ly + lamp_h * 0.5, 60.0 * persp + 10.0, level, lamp_rgb);
        corridor_glow(lx, oy + sh * (0.66 - 0.20 * t), 74.0 * persp + 12.0, level * 0.8, lamp_rgb);
        /* Hanging wire from the ceiling to the lamp. */
        line(lx, oy + sh * (0.10 + 0.10 * t), lx, ly, 1.2, corridor_color(160, 0x000000));
        /* Wall dressing: a door, a pipe or a blood smear, by hash. */
        if (h2 > 0.62) {
            double dw = 34.0 * persp + 5.0;
            double dh = 62.0 * persp + 8.0;
            double dx = vx - sw * 0.30 * persp - dw * 0.5;
            double dy = oy + sh * (0.52 - 0.14 * t) - dh * 0.5;
            rect(dx, dy, dw, dh, corridor_color(255, 0x14161C));
            rect(dx, dy, dw, 2, corridor_color(150, 0x2A2E38));
            circle(dx + dw * 0.78, dy + dh * 0.55, 2.0 * persp + 0.8, corridor_color(180, lamp_rgb));
        } else if (h2 > 0.34) {
            double px = vx + sw * 0.30 * persp;
            double py = oy + sh * (0.20 + 0.30 * t);
            line(px, py, px, py + sh * 0.30 * persp, 3.0 * persp + 1.0, corridor_color(200, 0x232830));
        } else if (h3 > 0.72) {
            double bx = vx + (h3 - 0.5) * sw * 0.5 * persp;
            double by = oy + sh * (0.60 - 0.16 * t);
            rect(bx - 14.0 * persp, by, 28.0 * persp + 3.0, 5.0 * persp + 1.0, corridor_color(150, 0x4A0D12));
            rect(bx - 8.0 * persp, by + 5.0 * persp, 16.0 * persp + 2.0, 3.0 * persp + 1.0, corridor_color(110, 0x3A0A0F));
        }
        i = i + 1;
    }
    /* The far door: a faint red glow and the Enjoer sign. */
    {
        double dw = sw * 0.10;
        double dh = sh * 0.16;
        rect(vx - dw * 0.5, vy - dh * 0.5, dw, dh, corridor_color(255, 0x0A0B10));
        corridor_glow(vx, vy - dh * 0.5, dw * 0.9, 0.5, 0xFF3B30);
        text_scaled("ENJOER", vx - text_ink_width("ENJOER") * 0.22, vy - dh * 0.5 - 12, 0xFF6B5E, 0.45);
    }
    /* Fog: darkness thickening toward the vanishing point. */
    {
        double bands = 4;
        double b = 0;
        while (b < bands) {
            double t = b / bands;
            double y0 = vy - sh * 0.20 * (1.0 - t);
            double a = 30.0 + 90.0 * (1.0 - t);
            rect(ox, y0, sw, sh * 0.20 / bands + 1, corridor_color(a, 0x000000));
            b = b + 1;
        }
    }
    /* Ambient occlusion in the corners where wall meets floor. */
    {
        double steps = 4;
        double s = 0;
        while (s < steps) {
            double t = 1.0 - s / steps;
            double a = 46.0 * t * t;
            double w = sw * 0.10 * t + 2.0;
            rect(ox, oy + sh - sh * 0.16 * t, w, sh * 0.16 * t, corridor_color(a, 0x000000));
            rect(ox + sw - w, oy + sh - sh * 0.16 * t, w, sh * 0.16 * t, corridor_color(a, 0x000000));
            rect(ox, oy, w, sh * 0.10 * t, corridor_color(a, 0x000000));
            rect(ox + sw - w, oy, w, sh * 0.10 * t, corridor_color(a, 0x000000));
            s = s + 1;
        }
    }
    /* Dust motes drifting through the lamp light. */
    i = 0;
    while (i < CORRIDOR_DUST) {
        double h1 = hash01(i * 31.0 + 7.0);
        double h2 = hash01(i * 53.0 + 11.0);
        double drift = sin(corridor_t * (0.3 + h1 * 0.5) + i) * 14.0;
        double mx = ox + frac01(h1 + corridor_t * 0.008 * (0.5 + h2)) * sw + drift;
        double my = oy + frac01(h2 + corridor_t * 0.006 * (0.5 + h1)) * sh * 0.7 + sh * 0.15;
        double tw = 0.5 + 0.5 * sin(corridor_t * 2.0 + i * 1.3);
        double a = 26.0 * tw * corridor_flicker;
        if (a >= 1.0) {
            circle(mx, my, 1.1 + h1 * 1.4, corridor_color(a, lamp_rgb));
        }
        i = i + 1;
    }
}

static void draw_arena_background(void) {
    double scroll = corridor_scroll;
    if (player != NULL) {
        scroll = scroll + player->x * 0.35 + player->y * 0.22;
    }
    draw_corridor_view(battle_camera_x, battle_camera_y, scroll, CORRIDOR_SEGMENTS);
}

/* The same corridor behind the menus, drifting slowly on its own. */
static void draw_corridor_lobby(void) {
    draw_corridor_view(0, 0, corridor_scroll * 0.6 + corridor_t * 18.0, 5);
}

static double snow_active(void) {
    if (game_state == ST_SOLO || game_state == ST_ONLINE) {
        return winter_theme_on();
    }
    return 0;
}

static void update_weather(void) {
    /* The corridor breathes in every state: time, scroll and lamp flicker. */
    corridor_t = corridor_t + dt;
    corridor_scroll = corridor_scroll + dt * 26.0;
    if (corridor_t > 100000) {
        corridor_t = 0;
        corridor_scroll = 0;
    }
    {
        double drop = 1.0;
        if (hash01(floor(corridor_t * 5.0) * 23.0 + 9.0) > 0.93) {
            drop = 0.45;
        }
        corridor_flicker = clamp(0.84 + 0.13 * sin(corridor_t * 13.7) * sin(corridor_t * 7.3), 0.15, 1.0) * drop;
    }
    if (snow_active() == 0) {
        return;
    }
    snow_t = snow_t + dt;
    if (snow_t > 100000) {
        snow_t = 0;
    }
}

static double hash01(double i) {
    double v = sin(i * 127.1 + 11.7) * 43758.5453;
    return v - floor(v);
}

static double frac01(double v) {
    return v - floor(v);
}

/* Battle snow is anchored to the arena, rather than painted at fixed HUD
 * coordinates. Repeating the local pattern keeps a full snowfall visible
 * across the map while the camera makes every flake travel with the world. */
static double snow_world_screen_coord(double hash, double camera, double view, double margin) {
    double span = view + margin * 2;
    if (span <= 0) {
        return 0;
    }
    return -margin + frac01(hash - camera / span) * span;
}

static void flake_grow(double count) {
    while (flake_cached < count) {
        double k = 0;
        while (k < flake_fields) {
            arr_push(flake_cache, -1);
            k = k + 1;
        }
        flake_cached = flake_cached + 1;
    }
}

static void flake_refresh(double b, double i, double cyc) {
    arr_set(flake_cache, b, cyc);
    arr_set(flake_cache, b + 3, hash01(i * 7 + cyc * 131 + 1));
    arr_set(flake_cache, b + 4, hash01(i * 13 + cyc * 197 + 2));
    arr_set(flake_cache, b + 5, hash01(i * 29 + cyc * 57 + 3));
    arr_set(flake_cache, b + 6, hash01(i * 17 + cyc * 83 + 4));
}

static void draw_winter_precipitation(void) {
    double i = 0;
    while (i < event_rain_drops) {
        double h1 = hash01(i * 31 + 17);
        double h2 = hash01(i * 47 + 29);
        double ph = frac01(snow_t / (0.65 + h1 * 0.45) + h2);
        double x = snow_world_screen_coord(h1, battle_camera_x, screen_w, 4) + sin(snow_t * 2.1 + i) * 4;
        double y = snow_world_screen_coord(ph, battle_camera_y, screen_h, 4);
        line(x, y, x - 1.2, y + 4.2, 0.8, 0x8FB7D5E8);
        i = i + 1;
    }
    i = 0;
    while (i < event_hail_particles) {
        double h1 = hash01(i * 53 + 41);
        double h2 = hash01(i * 71 + 59);
        double ph = frac01(snow_t / (0.9 + h1 * 0.5) + h2);
        double x = snow_world_screen_coord(h1, battle_camera_x, screen_w, 3);
        double y = snow_world_screen_coord(ph, battle_camera_y, screen_h, 3);
        circle(x, y, 0.9 + 0.35 * hash01(i * 11 + 7), 0xBFE6F2FF);
        i = i + 1;
    }
}

static void draw_snow(void) {
    if (snow_active() == 0) {
        return;
    }
    flake_grow(event_flakes);
    double i = 0;
    while (i < event_flakes) {
        double b = i * flake_fields;
        double h1 = arr_get(flake_cache, b + 1);
        double h2 = arr_get(flake_cache, b + 2);
        if (h1 < 0) {
            h1 = hash01(i);
            h2 = hash01(i + 91);
            arr_set(flake_cache, b + 1, h1);
            arr_set(flake_cache, b + 2, h2);
        }
        double life = 2.2 + 2.6 * h1;
        double cyc = floor(snow_t / life + h2);
        if (arr_get(flake_cache, b) != cyc) {
            flake_refresh(b, i, cyc);
        }
        double ph = frac01(snow_t / life + h2);
        double hx = arr_get(flake_cache, b + 3);
        double hy = arr_get(flake_cache, b + 4);
        double hs = arr_get(flake_cache, b + 5);
        double hr = arr_get(flake_cache, b + 6);
        double s0 = 0.3 + 0.7 * hs;
        double s = s0 * (1 - ph);
        if (s > 0.02) {
            double xx = snow_world_screen_coord(hx, battle_camera_x, screen_w, 36);
            double yy = snow_world_screen_coord(hy, battle_camera_y, screen_h, 36);
            double hw = 32 * s;
            tex(xx - hw, yy - hw, SNOWFLAKE_TEX, hr * 2 * pi, s);
        }
        i = i + 1;
    }
    draw_winter_precipitation();
}

