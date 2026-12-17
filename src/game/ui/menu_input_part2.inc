static double classes_vel;
static double classes_swipe_travel;
static ScrollTrack classes_track;

static void classes_swipe_reset(void) {
    classes_swipe_id = -1;
    classes_swipe_card = -1;
    classes_swipe_moved = 0;
    classes_vel = 0;
    classes_swipe_travel = 0;
    scroll_track_reset(&classes_track);
}

static void classes_scroll_tick(void) {
    if (classes_scroll_needed() == 0) {
        classes_scroll = 0;
        classes_swipe_reset();
        return;
    }
    classes_scroll_clamp();
    if (classes_swipe_id >= 0) {
        classes_vel = 0;
        scroll_track_tick(&classes_track);
        return;
    }
    if (fabs(classes_vel) < 0.6) {
        classes_vel = 0;
        return;
    }
    double mx = classes_scroll_max();
    classes_scroll = classes_scroll + classes_vel * dt;
    classes_vel = classes_vel * exp(-4.8 * dt);
    if (classes_scroll <= 0) {
        classes_scroll = 0;
        classes_vel = 0;
    } else if (classes_scroll >= mx) {
        classes_scroll = mx;
        classes_vel = 0;
    }
}

static double classes_swipe_threshold(void) { return clamp(screen_w * 0.08, 48, 88); }

/* The shop screen mixes two kinds of control: the top buttons and the buy
 * pills are ordinary buttons that wait for the release, while the card body
 * stays a swipe card that pages instead of buying. */
#define CLASSES_CTRL_NONE 0
#define CLASSES_CTRL_BACK 1
#define CLASSES_CTRL_LEVELS 2
#define CLASSES_CTRL_SKINS 3
#define CLASSES_CTRL_PILL0 4

static double classes_control_at(double x, double y) {
    if (back_hit(x, y) == 1) {
        return CLASSES_CTRL_BACK;
    }
    if (hit_levels_btn(x, y) == 1) {
        return CLASSES_CTRL_LEVELS;
    }
    if (hit_skins_btn(x, y) == 1) {
        return CLASSES_CTRL_SKINS;
    }
    double vi = 0;
    double last = classes_visible_count();
    while (vi < last) {
        if (hit_class_pill(x, y, vi) == 1) {
            return CLASSES_CTRL_PILL0 + vi;
        }
        vi = vi + 1;
    }
    return CLASSES_CTRL_NONE;
}

static void classes_activate(double kind) {
    if (kind == CLASSES_CTRL_BACK) {
        start_transition(ST_LOBBY);
        return;
    }
    if (kind == CLASSES_CTRL_LEVELS) {
        start_transition(ST_LEVELS);
        return;
    }
    if (kind == CLASSES_CTRL_SKINS) {
        skin_msg_t = 0;
        skin_msg_class = -1;
        skin_msg_skin = -1;
        start_transition(ST_SKINS);
        return;
    }
    double vi = kind - CLASSES_CTRL_PILL0;
    pick_class(visible_class_at(vi));
}

static void touch_classes(double x, double y, double action, double id) {
    if (action == 3) {
        (void)ui_act_take(id);
        if (classes_swipe_id < 0 || id == classes_swipe_id) classes_swipe_reset();
        return;
    }
    if (action == 2) {
        if (classes_swipe_id != id || classes_swipe_id == -1) {
            return;
        }
        double d = classes_swipe_last_x - x;
        classes_swipe_last_x = x;
        if (fabs(d) < 1e-6) return;
        classes_swipe_travel = classes_swipe_travel + fabs(d);
        if (classes_scroll_needed() == 1) {
            classes_scroll_by(d);
            scroll_track_move(&classes_track, d);
            if (classes_swipe_travel > 12 || fabs(x - classes_swipe_start_x) > classes_swipe_threshold() * 0.35) {
                classes_swipe_moved = 1;
                press_points_drop(id);
            }
        }
        return;
    }
    if (action == 1) {
        /* An ordinary control acts when the finger lifts on it. */
        double kind = ui_act_release(id, classes_control_at(x, y));
        if (kind != CLASSES_CTRL_NONE) {
            play_button_click();
            classes_activate(kind);
            return;
        }
        if (classes_swipe_id != id) return;
        double vi = classes_swipe_card;
        double moved = classes_swipe_moved;
        classes_swipe_id = -1;
        classes_swipe_card = -1;
        classes_swipe_moved = 0;
        classes_swipe_travel = 0;
        classes_vel = classes_scroll_needed() == 1 ? scroll_track_release(&classes_track, 2400.0) : 0;
        if (moved == 0 && vi >= 0 && hit_class_card(x, y, vi) == 1) {
            classes_vel = 0;
            play_button_click();
            pick_class(visible_class_at(vi));
        }
        return;
    }
    if (action != 0) return;
    if (classes_swipe_id >= 0 && id != classes_swipe_id) {
        press_points_drop(id);
        return;
    }
    /* The top buttons and the pills only claim themselves here: the command
     * runs on the release. */
    {
        double kind = classes_control_at(x, y);
        if (kind != CLASSES_CTRL_NONE) {
            classes_swipe_reset();
            ui_act_claim(kind, id);
            return;
        }
    }
    double vi = 0;
    double last = classes_visible_count();
    while (vi < last) {
        if (hit_class_card(x, y, vi) == 1) {
            classes_vel = 0;
            scroll_track_reset(&classes_track);
            classes_swipe_id = id;
            classes_swipe_start_x = x;
            classes_swipe_start_y = y;
            classes_swipe_last_x = x;
            classes_swipe_moved = 0;
            classes_swipe_travel = 0;
            classes_swipe_card = vi;
            return;
        }
        vi = vi + 1;
    }
    if (classes_swipe_zone(x, y) == 1) {
        classes_vel = 0;
        scroll_track_reset(&classes_track);
        classes_swipe_id = id;
        classes_swipe_start_x = x;
        classes_swipe_start_y = y;
        classes_swipe_last_x = x;
        classes_swipe_moved = 0;
        classes_swipe_travel = 0;
        classes_swipe_card = -1;
    }
}


static void touch_menu(double x, double y, double action, double id) {
    if (game_state == ST_CLASSES) {
        touch_classes(x, y, action, id);
        return;
    }
    if (game_state == ST_ACHIEVEMENTS) {
        touch_achievements(x, y, action, id);
        return;
    }
    if (game_state == ST_ROOMS) {
        touch_rooms(x, y, action, id);
        return;
    }
    if (game_state == ST_WHEEL) {
        touch_wheel(x, y, action, id);
        return;
    }
    if (game_state == ST_MODES) {
        touch_modes(x, y, action, id);
        return;
    }
    if (game_state == ST_BOSS_LEVELS) {
        touch_boss_levels(x, y, action, id);
        return;
    }
    if (game_state == ST_SETTINGS) {
        touch_settings(x, y, action, id);
        return;
    }
    if (game_state == ST_LOGIN) {
        touch_login(x, y, action, id);
        return;
    }
    if (game_state == ST_LEVELS) {
        touch_levels(x, y, action, id);
        return;
    }
    if (game_state == ST_BPASS) {
        touch_bpass(x, y, action, id);
        return;
    }
    if (game_state == ST_SKINS) {
        touch_skins(x, y, action, id);
        return;
    }
    if (game_state == ST_LEADERBOARD) {
        touch_leaderboard(x, y, action, id);
        return;
    }
    if (game_state == ST_PROMO) {
        touch_promo(x, y, action, id);
    }
}
