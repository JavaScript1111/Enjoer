/* Grounds levels screen: the gauntlet path keeps its colored nodes and trails,
 * while the New Year theme switches the backdrop to plain white. */

#define boss_lv_nodes_n 6
#define boss_lv_dots_n 4

static const double boss_lv_nodes[boss_lv_nodes_n][4] = {
    {145, 250, 62, 38}, {560, 350, 62, 38}, {395, 500, 62, 38},
    {965, 470, 62, 38}, {825, 705, 62, 38}, {1265, 675, 72, 44},
};

/* Pairs of joined nodes: the dotted trails of the gauntlet path. */
static const double boss_lv_edges[5][2] = {
    {0, 1}, {1, 3}, {3, 5}, {2, 4}, {4, 5},
};

static double boss_lv_scale(void) {
    double s = screen_w / 1350.0;
    if (screen_h / 780.0 < s) {
        s = screen_h / 780.0;
    }
    return s;
}

static double boss_lv_ox(void) { return (screen_w - 1350 * boss_lv_scale()) / 2; }
static double boss_lv_oy(void) { return (screen_h - 780 * boss_lv_scale()) / 2; }

static double boss_level_node_x(double i) {
    return boss_lv_ox() + boss_lv_nodes[(int)i][0] * boss_lv_scale();
}

static double boss_level_node_y(double i) {
    return boss_lv_oy() + boss_lv_nodes[(int)i][1] * boss_lv_scale();
}

static double boss_lv_back_x(void) { return 20; }
static double boss_lv_back_y(void) { return 20; }
static double boss_lv_back_w(void) { return 124; }
static double boss_lv_back_h(void) { return 52; }

/* Filled ellipse from stacked scanline rects. */
static void boss_lv_oval(double cx, double cy, double rx, double ry, uint32_t color) {
    if (rx <= 0 || ry <= 0) {
        return;
    }
    double step = ry > 20 ? 2.0 : 1.0;
    double y = 0 - ry;
    while (y < ry) {
        double t = (y + step / 2) / ry;
        if (t > 1) {
            t = 1;
        }
        if (t < -1) {
            t = -1;
        }
        double w = rx * sqrt(1 - t * t);
        rect(cx - w, cy + y, 2 * w, step + 0.5, color);
        y = y + step;
    }
}

/* Give the level nodes and trail dots a subtle vertical highlight. */
static void boss_lv_oval_gradient(double cx, double cy, double rx, double ry, uint32_t top, uint32_t bottom) {
    if (rx <= 0 || ry <= 0) {
        return;
    }
    double step = ry > 20 ? 2.0 : 1.0;
    double y = 0 - ry;
    while (y < ry) {
        double pos = clamp((y + step / 2) / ry, -1, 1);
        double t = (pos + 1) * 0.5;
        double half_w = rx * sqrt(1 - pos * pos);
        rect(cx - half_w, cy + y, 2 * half_w, step + 0.5, (uint32_t)blend_color(top, bottom, t));
        y = y + step;
    }
}

/* Red level node (or yellow trail dot) with outline and a slight gradient. */
static void boss_lv_blob(double cx, double cy, double rx, double ry, uint32_t fill) {
    double out = rx > 30 ? 5.0 : 3.0;
    uint32_t top = (uint32_t)blend_color(fill, RGB(255,255,255), 0.10);
    uint32_t bottom = (uint32_t)blend_color(fill, RGB(0,0,0), 0.08);
    boss_lv_oval(cx, cy, rx + out, ry + out, 0x000000);
    boss_lv_oval_gradient(cx, cy, rx, ry, top, bottom);
}

static void draw_boss_levels(void) {
    double s = boss_lv_scale();
    /* New Year uses a perfectly flat white field; the regular path keeps orange. */
    uint32_t backdrop = winter_theme_on() == 1 ? RGB(255,255,255) : RGB(247,147,30);
    rect(0, 0, screen_w, screen_h, backdrop);
    draw_christmas_under_notices();
    /* Dotted yellow trails between the nodes. */
    double e = 0;
    while (e < 5) {
        double a = boss_lv_edges[(int)e][0];
        double b = boss_lv_edges[(int)e][1];
        double ax = boss_lv_nodes[(int)a][0];
        double ay = boss_lv_nodes[(int)a][1];
        double bx = boss_lv_nodes[(int)b][0];
        double by = boss_lv_nodes[(int)b][1];
        double dx = bx - ax;
        double dy = by - ay;
        double d = sqrt(dx * dx + dy * dy);
        double ar = boss_lv_nodes[(int)a][2];
        double br = boss_lv_nodes[(int)b][2];
        double k = 0;
        while (k < boss_lv_dots_n) {
            double t = (ar + 22 + (d - ar - br - 44) * (k + 1) / (boss_lv_dots_n + 1)) / d;
            boss_lv_blob(boss_lv_ox() + (ax + dx * t) * s, boss_lv_oy() + (ay + dy * t) * s,
                         12 * s, 10 * s, RGB(242, 242, 38));
            k = k + 1;
        }
        e = e + 1;
    }
    /* The six Grounds level nodes: grey until the previous boss is beaten. */
    double i = 0;
    while (i < boss_lv_nodes_n) {
        uint32_t fill = RGB(230, 22, 28);
        double rx = boss_lv_nodes[(int)i][2] * s;
        double ry = boss_lv_nodes[(int)i][3] * s;
        double nx = boss_level_node_x(i);
        double ny = boss_level_node_y(i);
        double p;
        if (i > ground_won) {
            fill = RGB(120, 120, 120);
        }
        /* A pressed node darkens like every other control in the game. */
        p = button_press_k_oval(nx, ny, rx + 12, ry + 12);
        boss_lv_blob(nx, ny, rx, ry, (uint32_t)shade(fill, 1 - PRESS_SHADE * p));
        i = i + 1;
    }
    /* Use the same labeled Back control as the other screens. */
    button_fixed(tr_back(), boss_lv_back_x(), boss_lv_back_y(), boss_lv_back_w(), boss_lv_back_h(), ui_purple);
}

static double hit_boss_levels_node(double x, double y) {
    double i = 0;
    while (i < boss_lv_nodes_n) {
        double dx = (x - boss_level_node_x(i)) / (boss_lv_nodes[(int)i][2] + 12);
        double dy = (y - boss_level_node_y(i)) / (boss_lv_nodes[(int)i][3] + 12);
        if (dx * dx + dy * dy <= 1) {
            return i;
        }
        i = i + 1;
    }
    return -1;
}

/* The Grounds path Back control and level nodes claim on touch and activate
 * only after release. */
#define BOSS_CTRL_NONE 0
#define BOSS_CTRL_BACK 1
#define BOSS_CTRL_NODE0 2

static double boss_levels_control_at(double x, double y) {
    if (hit_button(x, y, boss_lv_back_x(), boss_lv_back_y(), boss_lv_back_w(), boss_lv_back_h()) == 1) {
        return BOSS_CTRL_BACK;
    }
    double n = hit_boss_levels_node(x, y);
    if (n >= 0) {
        return BOSS_CTRL_NODE0 + n;
    }
    return BOSS_CTRL_NONE;
}

static void boss_levels_activate(double kind) {
    if (kind == BOSS_CTRL_BACK) {
        start_transition(ST_MODES);
        return;
    }
    double n = kind - BOSS_CTRL_NODE0;
    /* Locked levels stay closed until the previous boss is beaten. */
    if (n > ground_won) {
        return;
    }
    /* Every Grounds level runs its own boss with the shared kit. */
    boss_level = n + 1;
    start_transition(ST_BOSS);
}

static void touch_boss_levels(double x, double y, double action, double id) {
    if (action == 3) {
        (void)ui_act_take(id);
        return;
    }
    if (action == 1) {
        double kind = ui_act_release(id, boss_levels_control_at(x, y));
        if (kind == BOSS_CTRL_NONE) {
            return;
        }
        play_button_click();
        boss_levels_activate(kind);
        return;
    }
    if (action != 0) {
        return;
    }
    double kind = boss_levels_control_at(x, y);
    if (kind != BOSS_CTRL_NONE) {
        ui_act_claim(kind, id);
    }
}
