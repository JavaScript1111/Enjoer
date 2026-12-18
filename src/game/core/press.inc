/* Multi-touch rounded-rectangle hit testing and pressed-colour pulses. */

/* Test whether point lies inside a rounded rectangle. */
static double hit_round(double px, double py, double x, double y, double w, double h, double rad) {
    if (hit_rect(px, py, x, y, w, h) == 0) {
        return 0;
    }
    if (rad > w / 2) {
        rad = w / 2;
    }
    if (rad > h / 2) {
        rad = h / 2;
    }
    if (rad <= 0) {
        return 1;
    }
    double cx = clamp(px, x + rad, x + w - rad);
    double cy = clamp(py, y + rad, y + h - rad);
    double dx = px - cx;
    double dy = py - cy;
    return dx * dx + dy * dy <= rad * rad ? 1 : 0;
}

/* Test against the same animated bounds that the button renderer uses. */
static double hit_button(double px, double py, double x, double y, double w, double h) {
    return hit_round(px, py, ui_button_draw_x(x, y), y, w, h, btn_radius);
}

/* Geometry changes are visual only; hit-testing stays at the normal bounds. */
#define PRESS_IN_TIME 0.06
#define PRESS_OUT_TIME 0.13
#define PRESS_SHADE 0.35

/* Touches that went down and have not found their button yet, one per finger. */
#define PRESS_POINTS 4
/* Squeezes running right now, one per pressed button. */
#define PRESS_PULSES 4

static double press_point_x[PRESS_POINTS];
static double press_point_y[PRESS_POINTS];
static double press_point_now_x[PRESS_POINTS], press_point_now_y[PRESS_POINTS];
static double press_point_id[PRESS_POINTS];
static double press_point_n;

static double press_k[PRESS_PULSES];
static double press_phase[PRESS_PULSES];
static double press_btn_x[PRESS_PULSES];
static double press_btn_y[PRESS_PULSES];
static double press_btn_w[PRESS_PULSES];
static double press_btn_h[PRESS_PULSES];
static double press_btn_gen[PRESS_PULSES];
/* A claimed pulse stays dark while the finger that claimed it is still down:
 * the control keeps its pressed face for as long as it is really held. */
static double press_held[PRESS_PULSES];
static double press_hold_id[PRESS_PULSES];
static double press_hold_x[PRESS_PULSES], press_hold_y[PRESS_PULSES];
static double press_spring[PRESS_PULSES], press_velocity[PRESS_PULSES];

/* Active overlay layer (0 screen, 1 warning/chat, 2 docs, 3 account). */
static double press_overlay;

/* Return 1 when current draw layer is occluded by an active modal or transition. */
static double press_covered(void) {
    if (acct_open != 0) {
        return press_overlay != 3;
    }
    if (docs_open == 1) {
        return press_overlay != 2;
    }
    if (warn_open == 1) {
        return press_overlay != 1;
    }
    if (press_overlay == 1) {
        return 0;
    }
    if (game_state == ST_SOLO || game_state == ST_ONLINE) {
        return game_state == ST_ONLINE && chat_open == 1;
    }
    return 0;
}

/* Record or update active touch point for pointer `id`. */
static void press_points_add(double x, double y, double id) {
    double i = 0;
    while (i < press_point_n) {
        if (press_point_id[(int)i] == id) {
            press_point_x[(int)i] = x;
            press_point_y[(int)i] = y;
            press_point_now_x[(int)i] = x; press_point_now_y[(int)i] = y;
            return;
        }
        i = i + 1;
    }
    if (press_point_n >= PRESS_POINTS) {
        /* Older fingers keep their buttons: the newest touch is the one to go. */
        press_point_n = PRESS_POINTS - 1;
    }
    press_point_x[(int)press_point_n] = x;
    press_point_y[(int)press_point_n] = y;
    press_point_now_x[(int)press_point_n] = x; press_point_now_y[(int)press_point_n] = y;
    press_point_id[(int)press_point_n] = id;
    press_point_n = press_point_n + 1;
}

/* A drag only updates an already claimed finger; it cannot press a button
 * merely by moving over it. */
static void press_points_move(double x, double y, double id) {
    /* The move can arrive before the first draw; keep the down location for
     * ownership and the latest location for the visual feedback separately. */
    for (int i = 0; i < (int)press_point_n; ++i) {
        if (press_point_id[i] == id) { press_point_now_x[i] = x; press_point_now_y[i] = y; }
    }
    for (int i = 0; i < PRESS_PULSES; ++i) {
        if (press_held[i] == 1 && press_hold_id[i] == id) {
            press_hold_x[i] = x; press_hold_y[i] = y;
        }
    }
}

/* One finger up: only its own point leaves the queue. */
static void press_points_drop(double id) {
    double i = 0;
    /* The finger is gone, so a control it held must fade back on its own. */
    while (i < PRESS_PULSES) {
        if (press_held[(int)i] == 1 && press_hold_id[(int)i] == id) {
            /* A release outside must not revive an invisible press pulse. */
            if (hit_round(press_hold_x[(int)i], press_hold_y[(int)i],
                          press_btn_x[(int)i], press_btn_y[(int)i], press_btn_w[(int)i],
                          press_btn_h[(int)i], btn_radius) == 0) {
                press_k[(int)i] = press_phase[(int)i] = 0;
                press_spring[(int)i] = press_velocity[(int)i] = 0;
            }
            press_held[(int)i] = 0;
        }
        i = i + 1;
    }
    i = 0;
    while (i < press_point_n) {
        if (press_point_id[(int)i] == id) {
            double j = i;
            while (j + 1 < press_point_n) {
                press_point_x[(int)j] = press_point_x[(int)(j + 1)];
                press_point_y[(int)j] = press_point_y[(int)(j + 1)];
                press_point_now_x[(int)j] = press_point_now_x[(int)(j + 1)];
                press_point_now_y[(int)j] = press_point_now_y[(int)(j + 1)];
                press_point_id[(int)j] = press_point_id[(int)(j + 1)];
                j = j + 1;
            }
            press_point_n = press_point_n - 1;
            return;
        }
        i = i + 1;
    }
}

/* End-of-frame cleanup only discards unclaimed downs, not active holds. */
static void press_points_clear_unclaimed(void) { press_point_n = 0; }

static void press_points_clear(void) {
    press_point_n = 0;
    for (int i = 0; i < PRESS_PULSES; ++i) press_held[i] = 0;
}

/* Clear all active press pulses on screen change. */
static void press_pulses_clear(void) {
    double i = 0;
    while (i < PRESS_PULSES) {
        press_k[(int)i] = 0;
        press_phase[(int)i] = 0;
        press_held[(int)i] = 0;
        press_hold_id[(int)i] = -1;
        press_spring[(int)i] = press_velocity[(int)i] = 0;
        i = i + 1;
    }
}

/* Claim or restart a pressed-colour pulse for the given control bounds.
 * The control turns dark at once: a button that opens a screen fades out
 * with it, so a slow fade-in would hide the pressed face completely. */
static void press_pulse_claim(double x, double y, double w, double h, double id, double px, double py) {
    double i = 0;
    double slot = -1;
    while (i < PRESS_PULSES) {
        double same = press_phase[(int)i] != 0 && press_btn_gen[(int)i] == ui_nav_gen && x == press_btn_x[(int)i] &&
                      y == press_btn_y[(int)i] && w == press_btn_w[(int)i] && h == press_btn_h[(int)i];
        if (same == 1) {
            press_k[(int)i] = 1;
            press_phase[(int)i] = 1;
            press_held[(int)i] = 1;
            press_hold_id[(int)i] = id;
            press_hold_x[(int)i] = px; press_hold_y[(int)i] = py;
            return;
        }
        if (slot < 0 && press_phase[(int)i] == 0) {
            slot = i;
        }
        i = i + 1;
    }
    if (slot < 0) {
        slot = 0;
    }
    press_btn_x[(int)slot] = x;
    press_btn_y[(int)slot] = y;
    press_btn_w[(int)slot] = w;
    press_btn_h[(int)slot] = h;
    press_btn_gen[(int)slot] = ui_nav_gen;
    press_k[(int)slot] = 1;
    press_phase[(int)slot] = 1;
    press_held[(int)slot] = 1;
    press_hold_id[(int)slot] = id;
    press_hold_x[(int)slot] = px; press_hold_y[(int)slot] = py;
    press_spring[(int)slot] = 0.35; press_velocity[(int)slot] = 0;
}

/* Keep ownership outside the button so dragging back in restores feedback. */
static double press_inside(int i) {
    return press_held[i] == 1 &&
        hit_round(press_hold_x[i], press_hold_y[i], press_btn_x[i], press_btn_y[i],
                  press_btn_w[i], press_btn_h[i], btn_radius) == 1;
}

/* Claim touch points inside rounded control bounds and return a smooth press factor. */
static double button_press_k_round(double x, double y, double w, double h, double rad) {
    double i = 0;
    double best = 0;
    if (press_covered() == 0) {
        while (i < press_point_n) {
            if (hit_round(press_point_x[(int)i], press_point_y[(int)i], x, y, w, h, rad) == 1) {
                double id = press_point_id[(int)i];
                double px = press_point_now_x[(int)i], py = press_point_now_y[(int)i];
                press_points_drop(id);
                press_pulse_claim(x, y, w, h, id, px, py);
                continue;
            }
            i = i + 1;
        }
    }
    i = 0;
    while (i < PRESS_PULSES) {
        double same = press_phase[(int)i] != 0 && press_btn_gen[(int)i] == ui_nav_gen && x == press_btn_x[(int)i] &&
                      y == press_btn_y[(int)i] && w == press_btn_w[(int)i] && h == press_btn_h[(int)i];
        if (same == 1) {
            /* Smoothstep: pressed shading eases in and out. */
            double p = press_held[(int)i] == 1 && press_inside((int)i) == 0 ? 0 : press_k[(int)i];
            double eased = p * p * (3 - 2 * p);
            if (eased > best) {
                best = eased;
            }
        }
        i = i + 1;
    }
    return best;
}

static double button_press_k(double x, double y, double w, double h) {
    return button_press_k_round(x, y, w, h, btn_radius);
}

/* Claim touch points inside an oval control and return a smooth press factor.
 * Oval controls (the Grounds level nodes) cannot use the rounded rectangle
 * test, but they still have to show the very same pressed face. */
static double button_press_k_oval(double cx, double cy, double rx, double ry) {
    double i = 0;
    double best = 0;
    if (rx <= 0 || ry <= 0) {
        return 0;
    }
    if (press_covered() == 0) {
        while (i < press_point_n) {
            double dx = (press_point_x[(int)i] - cx) / rx;
            double dy = (press_point_y[(int)i] - cy) / ry;
            if (dx * dx + dy * dy <= 1) {
                double id = press_point_id[(int)i];
                double px = press_point_now_x[(int)i], py = press_point_now_y[(int)i];
                press_points_drop(id);
                press_pulse_claim(cx - rx, cy - ry, rx * 2, ry * 2, id, px, py);
                continue;
            }
            i = i + 1;
        }
    }
    i = 0;
    while (i < PRESS_PULSES) {
        double same = press_phase[(int)i] != 0 && press_btn_gen[(int)i] == ui_nav_gen &&
                      press_btn_x[(int)i] == cx - rx && press_btn_y[(int)i] == cy - ry &&
                      press_btn_w[(int)i] == rx * 2 && press_btn_h[(int)i] == ry * 2;
        if (same == 1) {
            double p = press_held[(int)i] == 1 && press_inside((int)i) == 0 ? 0 : press_k[(int)i];
            double eased = p * p * (3 - 2 * p);
            if (eased > best) {
                best = eased;
            }
        }
        i = i + 1;
    }
    return best;
}

/* The same unscaled bounds identify the pulse even as its face springs. */
static int press_button_slot(double x, double y, double w, double h) {
    for (int i = 0; i < PRESS_PULSES; ++i)
        if (press_phase[i] != 0 && press_btn_gen[i] == ui_nav_gen &&
            press_btn_x[i] == x && press_btn_y[i] == y && press_btn_w[i] == w && press_btn_h[i] == h)
            return i;
    return -1;
}
static double press_button_scale(double x, double y, double w, double h) {
    int i = press_button_slot(x, y, w, h);
    return i < 0 || (press_held[i] == 1 && press_inside(i) == 0)
               ? 1 : 1 + 0.05 * clamp(press_spring[i], -0.25, 1.2);
}
static void press_button_glow(double x, double y, double w, double h,
                              double bx, double by, double bw, double bh, double rad, double alpha) {
    int i = press_button_slot(x, y, w, h);
    if (i < 0 || press_held[i] != 1 || press_covered() != 0 || alpha <= 0.001 || w <= 0 || h <= 0) return;
    /* The luminous spot may overlap the face even just outside its bounds.
     * Its own falloff and rounded clipping hide it once the finger is far. */
    double px = press_hold_x[i];
    double py = press_hold_y[i];
    double radius = fmax(1, fmin(bw * 0.28, bh * 0.90));
    if (px <= bx - radius || px >= bx + bw + radius ||
        py <= by - radius || py >= by + bh + radius) return;
    cb_button_glow(bx, by, bw, bh, rad, px, py, alpha);
}

static void update_button_press(void) {
    double i = 0;
    while (i < PRESS_PULSES) {
        if (press_phase[(int)i] != 0) {
            /* Damped spring, stepped in small fixed slices for low frame rates. */
            double remain = clamp(dt, 0, 0.1);
            while (remain > 0) {
                double step = remain < 0.008 ? remain : 0.008;
                double target = press_inside((int)i) == 1 ? 1 : 0;
                press_velocity[(int)i] += (240 * (target - press_spring[(int)i]) - 22 * press_velocity[(int)i]) * step;
                press_spring[(int)i] += press_velocity[(int)i] * step;
                remain -= step;
            }
        }
        if (press_phase[(int)i] == 1) {
            press_k[(int)i] = press_k[(int)i] + dt / PRESS_IN_TIME;
            if (press_k[(int)i] >= 1) {
                press_k[(int)i] = 1;
                press_phase[(int)i] = 2;
            }
        } else if (press_phase[(int)i] == 2) {
            if (press_held[(int)i] == 1) {
                /* Keep the pressed appearance until the finger lifts. */
                press_k[(int)i] = 1;
            } else {
                press_k[(int)i] = press_k[(int)i] - dt / PRESS_OUT_TIME;
                if (press_k[(int)i] <= 0) {
                    /* Back to rest. */
                    press_k[(int)i] = 0;
                    if (fabs(press_spring[(int)i]) < 0.015 && fabs(press_velocity[(int)i]) < 0.12) {
                        press_phase[(int)i] = 0;
                        press_spring[(int)i] = press_velocity[(int)i] = 0;
                    }
                }
            }
        }
        i = i + 1;
    }
}
