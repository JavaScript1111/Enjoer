/* Texture packs screen: pick which pack replaces the built-in assets. */

static double packs_open;
static double packs_scroll;
static double packs_sel = -1;
static double packs_fs_open;
/* The Packs window has its own closing animation: the sheet travels down and
 * dissolves into the lobby while the screen stays rendered and keeps eating
 * every touch until the animation is really over. */
static double packs_closing;
static double packs_close_t;
static double packs_close_from = 1;
/* Opening mirrors the close transition: the sheet slides in from above and
 * fades into the lobby instead of appearing all at once. */
static double packs_opening;
static double packs_open_t;
/* The Close button holds its dark press for a moment before the window
 * starts to leave, so the tap is clearly registered. */
static double packs_close_press;
#define PACKS_CLOSE_HOLD 0.07
#define PACKS_CLOSE_TIME 0.22
#define PACKS_OPEN_TIME 0.26
static void fs_open_picker(void);

static const char *tr_packs_btn(void) { return packs_tr("Паки", "Packs"); }
static const char *tr_packs_title(void) { return packs_tr("Текстурпаки", "Texture packs"); }
static const char *tr_packs_none(void) {
    return packs_tr("Паков нет. Импорт или папка packs.", "No packs. Import one or use the packs folder.");
}
static const char *tr_packs_hint(void) {
    return packs_tr("Свой пак: Экспорт -> .zip, правь PNG, Импорт",
                    "Make a pack: Export -> .zip, edit the PNGs, Import");
}
static const char *tr_packs_off(void) { return packs_tr("Обычные", "Built-in"); }
static const char *tr_packs_import(void) { return packs_tr("Импорт", "Import"); }
static const char *tr_packs_export(void) { return packs_tr("Экспорт", "Export"); }
static const char *tr_packs_example(void) { return packs_tr("Скачать пример", "Download example"); }
static const char *tr_packs_refresh(void) { return packs_tr("Обновить", "Refresh"); }
static const char *tr_packs_close(void) { return packs_tr("Закрыть", "Close"); }
static const char *tr_packs_nopicker(void) {
    return packs_tr("Системный выбор файла недоступен", "No system file picker here");
}

/* The hint under the title is a timed message: it must disappear on its own.
 * The engine ticks it once per frame while the Packs window is open. */
static void packs_tick_msg(void) {
    pack_import_tick();
    pack_export_tick();
    packs_msg_t = tick_down(packs_msg_t);
    if (packs_msg_t <= 0)
        packs_msg[0] = 0;
}

/* 0 while the Packs window rests, 1 when it has left the screen. */
static double packs_close_progress(void) {
    double p;
    if (packs_closing != 1) {
        return 0;
    }
    p = clamp((packs_close_t - PACKS_CLOSE_HOLD) / PACKS_CLOSE_TIME, 0, 1);
    /* Smoothstep: the window eases away instead of snapping off. */
    return p * p * (3 - 2 * p);
}

/* Opening and closing both ease the same sheet as one unit. */
static double packs_open_progress(void) {
    double p;
    if (packs_opening != 1) {
        return 1;
    }
    p = clamp(packs_open_t / PACKS_OPEN_TIME, 0, 1);
    return p * p * (3 - 2 * p);
}

/* How opaque the Packs window still is. */
static double packs_alpha(void) {
    if (packs_closing == 1) {
        return packs_close_from * (1 - packs_close_progress());
    }
    if (packs_opening == 1) {
        return packs_open_progress();
    }
    return 1;
}

/* The controls keep their exact size and travel with the sheet. */
static double packs_slide(void) {
    double distance = screen_h + 52;
    if (packs_closing == 1) {
        double start = -(1 - packs_close_from) * distance;
        return start + packs_close_progress() * (distance - start);
    }
    if (packs_opening == 1) {
        return -(1 - packs_open_progress()) * distance;
    }
    return 0;
}

static void packs_tick(void) {
    packs_tick_msg();
    if (packs_opening == 1) {
        packs_open_t = packs_open_t + dt;
        if (packs_open_t >= PACKS_OPEN_TIME) {
            packs_opening = 0;
            packs_open_t = 0;
        }
    }
    if (packs_closing != 1) {
        return;
    }
    packs_close_t = packs_close_t + dt;
    if (packs_close_t < PACKS_CLOSE_HOLD) {
        /* The Close button keeps its dark press while the window waits. */
        packs_close_press = 1;
        return;
    }
    if (packs_close_t < PACKS_CLOSE_HOLD + PACKS_CLOSE_TIME) {
        /* The button stays dark for the whole leave: it must dissolve with
         * the sheet instead of snapping back to full brightness. */
        packs_close_press = 1;
        return;
    }
    /* The animation is over: the lobby takes the screen back. */
    packs_open = 0;
    packs_fs_open = 0;
    packs_closing = 0;
    packs_close_t = 0;
    packs_opening = 0;
    packs_open_t = 0;
    packs_close_press = 0;
    packs_msg_t = 0;
    ui_nav_gen = ui_nav_gen + 1;
    press_pulses_clear();
}

/* The layout never changes while the window is open: the sheet only travels
 * as a whole, so every control keeps its resting place. */
static double packs_card_w(void) { return fit_w(620); }
static double packs_card_x(void) { return center_x(packs_card_w()); }
static double packs_base_y(void) { return 26; }
static double packs_card_y(void) { return packs_base_y() + packs_slide(); }
static double packs_card_h(void) { return screen_h - 52; }
static double packs_rows_top(void) { return packs_base_y() + 96 + packs_slide(); }
static double packs_row_h(void) { return 52; }
/* Three fixed rows: navigation, import/export, then the downloadable sample. */
static double packs_actions_y(double row) {
    return packs_base_y() + packs_card_h() - 24 - (3 - row) * (btn_h + 10) + packs_slide();
}
static double packs_rows_visible(void) {
    /* Measured on the resting layout, so the number of rows never changes
     * while the sheet is travelling. */
    double space = packs_base_y() + packs_card_h() - 24 - 3 * (btn_h + 10) - 40 - (packs_base_y() + 96);
    double rows = floor(space / packs_row_h());
    if (rows < 1)
        rows = 1;
    return rows;
}
static double packs_row_y(double i) { return packs_rows_top() + (i - packs_scroll) * packs_row_h(); }
static double packs_action_w(void) { return (packs_card_w() - 40 - 2 * 10) / 3; }
static double packs_action_x(double col) { return packs_card_x() + 20 + col * (packs_action_w() + 10); }

static void draw_packs_lobby_button(void) {
    button_scaled(tr_packs_btn(), 16, 16, 92, 34, 0.45);
}

static int hit_packs_lobby_button(double x, double y) {
    return hit_rect(x, y, 16, 16, 92, 34);
}

/* The lobby is already on the screen behind this window. While it closes, the
 * Packs backdrop dissolves into that lobby instead of cutting to it. */
static void packs_screen_fill(double alpha) {
    double top = bg_screen;
    double bottom = bg_gradient_bottom;
    double h = bg_gradient_h;
    double bands = h / 2;
    double step = h / bands;
    double y0 = screen_h - h;
    double i = 0;
    if (active_theme_mode() == 1 && christmas_active() == 1) {
        top = christmas_bg_top;
        bottom = christmas_bg_bottom;
    }
    if (bands < bg_gradient_bands) {
        bands = bg_gradient_bands;
    }
    if (bands > 400) {
        bands = 400;
    }
    step = h / bands;
    /* The flat part and the gradient must not overlap, and the gradient bands
     * must tile exactly: a fading backdrop blends exactly once with the
     * lobby underneath it. */
    rect(0, 0, screen_w, y0 > 0 ? y0 : 0, ui_alpha_color((uint32_t)top, alpha));
    while (i < bands) {
        double t = (i + 1) / bands;
        double y = y0 + i * step;
        double y_next = y0 + (i + 1) * step;
        rect(0, y, screen_w, y_next - y, ui_alpha_color((uint32_t)blend_color(top, bottom, t), alpha));
        i = i + 1;
    }
    /* The winter snow belongs to the lobby underneath, so it must not linger
     * above a backdrop that is already dissolving. */
    if (alpha >= 0.999) {
        draw_christmas_under_notices();
    }
}

/* The pressed state of a Packs control is a darkening of its own face, the
 * same feedback every other button gives. The control never changes size. */
static uint32_t packs_press_color(double face, double p, double alpha) {
    return ui_alpha_color((uint32_t)shade(face, 1 - PRESS_SHADE * p), alpha);
}

/* Packs actions share the lobby button's spring and finger highlight. */
static void packs_button_scaled(const char *label, double x, double y, double w, double h, double scale) {
    double alpha = packs_alpha();
    double p = button_press_k(x, y, w, h);
    double s = press_button_scale(x, y, w, h);
    double bx = x + w * (1 - s) / 2, by = y + h * (1 - s) / 2;
    double bw = w * s, bh = h * s;
    button_face(bx, by, bw, bh,
                ui_alpha_color((uint32_t)blend_color(ui_purple, RGB(255,255,255), 0.05 * p), alpha));
    press_button_glow(x, y, w, h, bx, by, bw, bh, btn_radius, alpha);
    text_in_box(label, bx, by, bw, bh, ui_alpha_color((uint32_t)text_color, alpha), scale * s);
}

static void packs_close_button_scaled(const char *label, double x, double y, double w, double h, double scale) {
    packs_button_scaled(label, x, y, w, h, scale);
}

static void packs_open_screen(void) {
    packs_scan();
    packs_scroll = 0;
    packs_sel = -1;
    packs_open = 1;
    packs_closing = 0;
    packs_close_t = 0;
    packs_close_from = 1;
    packs_opening = 1;
    packs_open_t = 0;
    packs_close_press = 0;
    packs_msg_t = 0;
    ui_nav_gen = ui_nav_gen + 1;
    press_pulses_clear();
}

/* Start the closing animation. The screen stays open (and locked) until the
 * animation has finished. */
static void packs_close_screen(void) {
    if (packs_open != 1 || packs_closing == 1) {
        return;
    }
    packs_fs_open = 0;
    packs_close_from = packs_opening == 1 ? packs_open_progress() : 1;
    packs_opening = 0;
    packs_open_t = 0;
    packs_closing = 1;
    packs_close_t = 0;
    packs_close_press = 1;
}

static void packs_touch_row(double row) {
    int index = (int)(row + packs_scroll);
    if (index <= 0) {
        packs_sel = -1;
        packs_set_active("");
        return;
    }
    index = index - 1;
    if (index < 0 || index >= packs_count)
        return;
    packs_sel = (double)index;
    packs_set_active(packs_names[index]);
}

static void packs_import_press(void) {
#if defined(__ANDROID__)
    if (net_fs_pick_import() == 1) {
        /* Selection is asynchronous: wait for the descriptor returned after
         * the file manager closes, rather than treating this as an import. */
        pack_import_begin_wait();
        packs_msg_set(packs_tr("Выбери .zip", "Choose a .zip"));
    } else {
        packs_msg_set(tr_packs_nopicker());
    }
#else
    fs_open_picker();
#endif
}

static void draw_packs_row(double row, const char *label, int active) {
    double x = packs_card_x() + 20, y = packs_row_y(row), w = packs_card_w() - 40;
    double h = packs_row_h() - 8;
    double alpha = packs_alpha();
    double p = button_press_k(x, y, w, h);
    double face = active ? ui_purple : card_bg;
    /* A pack row is a selectable button too. It darkens on the press, exactly
     * like the shared buttons, and it never changes its own size. */
    button_face(x, y, w, h, packs_press_color(face, p, alpha));
    text_scaled(label, x + 16, y + 12, packs_press_color(text_color, p, alpha), 0.5);
    if (active == 1)
        text_scaled(">", x + w - 30, y + 12, packs_press_color(text_color, p, alpha), 0.5);
}

static void draw_packs(void) {
    double cx = packs_card_x(), cy = packs_card_y(), cw = packs_card_w(), ch = packs_card_h();
    double rows = packs_rows_visible(), i;
    double total = (double)packs_count + 1;
    double alpha = packs_alpha();
    /* Texture packs is a complete themed screen, not a dark overlay over the
     * lobby. On close, its backdrop dissolves into the lobby underneath while
     * the sheet itself travels down as a single window. */
    packs_screen_fill(alpha);
    roundrect(cx, cy, cw, ch, 18, ui_alpha_color((uint32_t)card_bg, alpha));
    ctext_scaled(tr_packs_title(), cy + 18, ui_alpha_color(text_color, alpha), 0.7);
    ctext_scaled(tr_packs_hint(), cy + 56, ui_alpha_color(RGB(152,152,152), alpha), 0.4);
    ctext_scaled(packs_msg, cy + 74, ui_alpha_color(RGB(184,184,184), alpha), 0.4);
    draw_packs_row(0, tr_packs_off(), packs_active[0] ? 0 : 1);
    i = 0;
    while (i < (double)packs_count && i < rows - 1) {
        draw_packs_row(i + 1, packs_label_of((int)(i + packs_scroll)),
                       strcmp(packs_names[(int)(i + packs_scroll)], packs_active) == 0);
        i = i + 1;
    }
    if (packs_count == 0 && rows > 2)
        ctext_scaled(tr_packs_none(), packs_rows_top() + 2 * packs_row_h() + 8,
                     ui_alpha_color(RGB(184,184,184), alpha), 0.45);
    if (total > rows) {
        char page[24];
        snprintf(page, sizeof(page), "%d/%d", (int)packs_scroll + 1, (int)(total - rows) + 1);
        text_scaled(page, cx + cw - 70, cy + 74, ui_alpha_color(RGB(152,152,152), alpha), 0.38);
    }
    packs_button_scaled("<", packs_action_x(0), packs_actions_y(0), packs_action_w(), btn_h, 0.5);
    packs_button_scaled(tr_packs_refresh(), packs_action_x(1), packs_actions_y(0), packs_action_w(), btn_h, 0.44);
    packs_button_scaled(">", packs_action_x(2), packs_actions_y(0), packs_action_w(), btn_h, 0.5);
    packs_button_scaled(tr_packs_import(), packs_action_x(0), packs_actions_y(1), packs_action_w(), btn_h, 0.44);
    packs_button_scaled(tr_packs_export(), packs_action_x(1), packs_actions_y(1), packs_action_w(), btn_h, 0.44);
    packs_close_button_scaled(tr_packs_close(), packs_action_x(2), packs_actions_y(1), packs_action_w(), btn_h, 0.44);
    packs_button_scaled(tr_packs_example(), packs_action_x(0), packs_actions_y(2),
                        2 * packs_action_w() + 10, btn_h, 0.40);
}

/* Every Packs control is an ordinary button: it claims itself on the touch
 * and runs on the release. */
#define PACKS_CTRL_NONE 0
#define PACKS_CTRL_PREV 1
#define PACKS_CTRL_NEXT 2
#define PACKS_CTRL_REFRESH 3
#define PACKS_CTRL_IMPORT 4
#define PACKS_CTRL_EXPORT 5
#define PACKS_CTRL_EXAMPLE 6
#define PACKS_CTRL_CLOSE 7
/* The visible rows start high enough to never meet the fixed controls. */
#define PACKS_CTRL_ROW0 100

static double packs_control_at(double x, double y) {
    double rows = packs_rows_visible(), i = 0;
    while (i < rows) {
        if (hit_rect(x, y, packs_card_x() + 20, packs_row_y(i), packs_card_w() - 40, packs_row_h() - 8) == 1) {
            return PACKS_CTRL_ROW0 + i;
        }
        i = i + 1;
    }
    if (hit_button(x, y, packs_action_x(0), packs_actions_y(0), packs_action_w(), btn_h) == 1) return PACKS_CTRL_PREV;
    if (hit_button(x, y, packs_action_x(2), packs_actions_y(0), packs_action_w(), btn_h) == 1) return PACKS_CTRL_NEXT;
    if (hit_button(x, y, packs_action_x(1), packs_actions_y(0), packs_action_w(), btn_h) == 1) return PACKS_CTRL_REFRESH;
    if (hit_button(x, y, packs_action_x(0), packs_actions_y(1), packs_action_w(), btn_h) == 1) return PACKS_CTRL_IMPORT;
    if (hit_button(x, y, packs_action_x(1), packs_actions_y(1), packs_action_w(), btn_h) == 1) return PACKS_CTRL_EXPORT;
    if (hit_button(x, y, packs_action_x(0), packs_actions_y(2), 2 * packs_action_w() + 10, btn_h) == 1) return PACKS_CTRL_EXAMPLE;
    if (hit_button(x, y, packs_action_x(2), packs_actions_y(1), packs_action_w(), btn_h) == 1) return PACKS_CTRL_CLOSE;
    return PACKS_CTRL_NONE;
}

static void packs_activate(double kind) {
    if (kind == PACKS_CTRL_PREV) {
        if (packs_scroll > 0)
            packs_scroll = packs_scroll - 1;
        return;
    }
    if (kind == PACKS_CTRL_NEXT) {
        if (packs_scroll + packs_rows_visible() < (double)packs_count + 1)
            packs_scroll = packs_scroll + 1;
        return;
    }
    if (kind == PACKS_CTRL_REFRESH) {
        packs_scan();
        packs_msg_set(tr_packs_refresh());
        return;
    }
    if (kind == PACKS_CTRL_IMPORT) {
        packs_import_press();
        return;
    }
    if (kind == PACKS_CTRL_EXPORT) {
        pack_export_save();
        return;
    }
    if (kind == PACKS_CTRL_EXAMPLE) {
        pack_example_save();
        return;
    }
    if (kind == PACKS_CTRL_CLOSE) {
        /* The Close button darkens first, then the window starts to leave. */
        packs_close_press = 1;
        packs_close_screen();
        return;
    }
    if (kind >= PACKS_CTRL_ROW0) {
        packs_touch_row(kind - PACKS_CTRL_ROW0);
        return;
    }
}

static void touch_packs(double x, double y, double action, double id) {
    if (action == 3) {
        press_points_drop(id);
        (void)ui_act_take(id);
        return;
    }
    /* The window is on its way out: it eats every touch until it is gone. */
    if (packs_closing == 1 || packs_opening == 1) {
        press_points_drop(id);
        (void)ui_act_take(id);
        return;
    }
    if (action == 1) {
        double kind = ui_act_release(id, packs_control_at(x, y));
        if (kind == PACKS_CTRL_NONE) {
            return;
        }
        play_button_click();
        packs_activate(kind);
        return;
    }
    if (action != 0)
        return;
    double kind = packs_control_at(x, y);
    if (kind != PACKS_CTRL_NONE) {
        ui_act_claim(kind, id);
    }
}
