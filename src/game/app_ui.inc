/* Two-tab interface: Ping and Internet Speed. Material You, dark theme. */
enum { TAB_PING, TAB_SPEED };
static int app_tab, app_dark, app_scrolling;
static float app_scroll, app_scroll_vel, app_down_y, app_down_scroll;
static float app_ping, app_ping_target, app_ping_time;
static float app_speed, app_speed_target, app_speed_time;
static float app_chart[120];
static int app_chart_n;

/* Clamp helper. */
static float clampf(float v, float lo, float hi) { return v<lo?lo:(v>hi?hi:v); }

/* Easing: smooth out-in-out for natural motion. */
/* Spring-based scrolling with inertia and rebound at boundaries. */
static void scroll_update(float dt) {
    float max_scroll = 0; /* content fits on one screen; no overscroll needed */
    if (fabsf(app_scroll_vel) > 0.5f || fabsf(app_scroll) > 0.5f) {
        app_scroll += app_scroll_vel * dt;
        app_scroll_vel *= powf(0.15f, dt); /* friction */
        /* Rebound at edges. */
        if (app_scroll < 0) { app_scroll_vel += (0 - app_scroll) * 12.0f * dt; app_scroll = clampf(app_scroll, -8, 0); }
        if (app_scroll > max_scroll) { app_scroll_vel += (max_scroll - app_scroll) * 12.0f * dt; app_scroll = clampf(app_scroll, max_scroll-8, max_scroll+8); }
    }
}

/* Simulated ping that drifts and jitters like a real connection. */
static void ping_update(float dt) {
    app_ping_time += dt;
    float target = 30 + 45 * sinf(app_ping_time * 0.9f) + 10 * sinf(app_ping_time * 3.1f);
    target = clampf(target, 15, 140);
    app_ping_target = app_ping_target + (target - app_ping_target) * clampf(dt * 2.0f, 0, 1);
    app_ping = app_ping + (app_ping_target - app_ping) * clampf(dt * 6.0f, 0, 1);
}

/* Simulated internet speed like a Bitcoin chart: rises and falls. */
static void speed_update(float dt) {
    app_speed_time += dt;
    float target = 40 + 50 * sinf(app_speed_time * 1.3f) + 25 * sinf(app_speed_time * 0.4f);
    target = clampf(target, 10, 150);
    app_speed_target = app_speed_target + (target - app_speed_target) * clampf(dt * 1.5f, 0, 1);
    app_speed = app_speed + (app_speed_target - app_speed) * clampf(dt * 4.0f, 0, 1);

    /* Keep a rolling history for the chart. */
    if (app_chart_n < 120) app_chart_n++;
    for (int i = app_chart_n - 1; i > 0; i--) app_chart[i] = app_chart[i - 1];
    app_chart[0] = app_speed;
}

static const char *ping_rating(float ms) {
    if (ms < 40) return "Отличный";
    if (ms < 70) return "Хороший";
    if (ms < 100) return "Плохой";
    return "Лучший";
}

static void app_reset(void) {
    app_tab = 0; app_dark = 1; app_scrolling = 0;
    app_scroll = 0; app_scroll_vel = 0; app_down_y = 0; app_down_scroll = 0;
    app_ping = 45; app_ping_target = 45; app_ping_time = 0;
    app_speed = 60; app_speed_target = 60; app_speed_time = 0;
    app_chart_n = 0;
    for (int i = 0; i < 120; i++) app_chart[i] = 60;
}

static float app_scale(void) { return fmaxf(0.1f, fminf(screen_w / 360.0f, screen_h / 360.0f)); }
static float app_left(void) { return (screen_w - 360.0f * app_scale()) * 0.5f; }
static float app_height(void) { return screen_h / app_scale(); }

static uint32_t app_gray(unsigned v) { return 0xff000000u | v | (v << 8) | (v << 16); }
static uint32_t app_mix(uint32_t a, uint32_t b, float t) {
    unsigned r = (unsigned)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t + 0.5f);
    unsigned g = (unsigned)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t + 0.5f);
    unsigned bl = (unsigned)((a & 255) * (1 - t) + (b & 255) * t + 0.5f);
    return 0xff000000u | (r << 16) | (g << 8) | bl;
}
static uint32_t app_surface(void) { return app_mix(app_gray(250), app_gray(20), (float)app_dark); }
static uint32_t app_container(void) { return app_mix(app_gray(242), app_gray(34), (float)app_dark); }
static uint32_t app_card(void) { return app_mix(app_gray(233), app_gray(43), (float)app_dark); }
static uint32_t app_fg(void) { return app_mix(app_gray(29), app_gray(230), (float)app_dark); }
static uint32_t app_muted(void) { return app_mix(app_gray(73), app_gray(199), (float)app_dark); }
static uint32_t app_primary(void) { return app_mix(0xff6750a4u, 0xffd0bcffu, (float)app_dark); }
static uint32_t app_onprimary(void) { return app_mix(0xffffffffu, 0xff381e72u, (float)app_dark); }

static void app_text(const char *str, float x, float y, float size, uint32_t c) {
    float s = app_scale();
    text_scaled_color(str, app_left() + x * s, (y + 3) * s, c, size * s);
}
static void app_center(const char *str, float x, float y, float size, uint32_t c) {
    app_text(str, x - text_ink_width(str) * size * 0.5f, y, size, c);
}
static void app_rect(float x, float y, float w, float h, float r, uint32_t c) {
    float s = app_scale();
    roundrect(app_left() + x * s, y * s, w * s, h * s, r * s, c);
}

static void app_tab_bar(float h) {
    rect(0, (h - 80) * app_scale(), (float)screen_w, 80 * app_scale(), app_container());
    const char *labels[] = { "Пинг", "Скорость интернета" };
    float w = 180;
    for (int i = 0; i < 2; i++) {
        float x = (360 - 2 * w) * 0.5f + i * w;
        int active = (i == app_tab);
        if (active) app_rect(x + 10, h - 64, w - 20, 40, 20, app_primary());
        app_text(labels[i], x + w / 2, h - 54, 0.45f, active ? app_onprimary() : app_muted());
    }
}

/* Ping tab: big value in middle, rating below. */
static void draw_ping(float h, float sc) {
    float cx = 180;
    rect(0, 0, (float)screen_w, (float)screen_h, app_surface());
    app_rect(0, 64 * sc, 360, (h - 144) * sc, 0, app_card());
    app_center("Пинг", cx, h * 0.30f, 0.55f, app_fg());
    char buf[16];
    snprintf(buf, sizeof(buf), "%.0f мс", app_ping);
    app_center(buf, cx, h * 0.42f, 1.6f, app_primary());
    app_center(ping_rating(app_ping), cx, h * 0.55f, 0.50f, app_muted());
    const char *ratings[] = { "Хороший", "Плохой", "Отличный", "Лучший" };
    float ry = h * 0.66f;
    app_text("Оценка:", 32, ry, 0.42f, app_muted());
    for (int i = 0; i < 4; i++) {
        float bx = 32 + i * 76;
        int on = (int)(app_ping / 25.0f) == i;
        app_rect(bx, ry + 24, 68, 34, 12, on ? app_primary() : app_card());
        app_text(ratings[i], bx + 34, ry + 40, 0.38f, on ? app_onprimary() : app_fg());
    }
}

/* Speed tab: Bitcoin-style line chart. */
static void draw_speed(float h, float sc) {
    float cx = 180;
    rect(0, 0, (float)screen_w, (float)screen_h, app_surface());
    app_rect(0, 64 * sc, 360, (h - 144) * sc, 0, app_card());
    app_center("Скорость интернета", cx, h * 0.22f, 0.55f, app_fg());
    app_center("Мбит/с", cx, h * 0.34f, 0.42f, app_muted());
    char buf[16];
    snprintf(buf, sizeof(buf), "%.0f", app_speed);
    app_center(buf, cx, h * 0.46f, 1.5f, app_primary());

    /* Chart area. */
    float gx = 40, gw = 280, gy = h * 0.62f, gh = h * 0.28f;
    app_rect(gx, gy, gw, gh, 8, app_container());
    float minv = 10, maxv = 150;
    float prevx = 0, prevy = 0;
    for (int i = 0; i < app_chart_n; i++) {
        float t = (float)i / (float)(app_chart_n - 1 > 0 ? app_chart_n - 1 : 1);
        float x = gx + t * gw;
        float v = clampf(app_chart[i], minv, maxv);
        float y = gy + gh - (v - minv) / (maxv - minv) * gh;
        if (i > 0) line(prevx, prevy, x, y, 3 * sc, app_primary());
        prevx = x; prevy = y;
    }
    app_text("В реальном времени", 32, gy + gh + 18, 0.38f, app_muted());
}

static void app_update(void) {
    float step = (float)clampf(dt, 0, 0.05);
    scroll_update(step);
    ping_update(step);
    speed_update(step);
}

static void app_touch(float px, float py, int action, int id) { (void)id;
    float s = app_scale(), x = (px - app_left()) / s, y = py / s;
    float h = app_height();
    if (action == 0) {
        app_down_y = y; app_down_scroll = app_scroll; app_scrolling = 0;
    } else if (action == 2) {
        float dy = y - app_down_y;
        if (fabsf(dy) > 6) { app_scrolling = 1; app_scroll = clampf(app_down_scroll - dy, -200, 200); app_scroll_vel = -dy * 2.0f; }
    } else if (action == 1) {
        /* Tab switch on bottom bar tap. */
        if (y >= h - 80) {
            float w = 180, x0 = (360 - 2 * w) * 0.5f;
            if (x >= x0 && x < x0 + w) app_tab = 0;
            else if (x >= x0 + w && x < x0 + 2 * w) app_tab = 1;
        }
        if (!app_scrolling && fabsf(y - app_down_y) < 6) {
            /* No interactive elements on content; tap just switches tabs if on bar. */
        }
        app_scrolling = 0;
    }
}

static int app_back(void) { return 0; }

static void app_draw(void) {
    float h = app_height(), sc = app_scale();
    if (app_tab == 0) draw_ping(h, sc);
    else draw_speed(h, sc);
    app_tab_bar(h);
    scroll_update(0);
}
