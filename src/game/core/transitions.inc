static int transition_is_combat(double state) {
    return state == ST_SOLO || state == ST_ONLINE || state == ST_BOSS;
}

/* Start audio cleanup at the beginning of the outgoing fade, not after the
 * next screen has already appeared. */
static void stop_combat_audio(void) {
    ability_sounds_stop();
    snd_stop(DISCO_MUSIC);
    snd_stop(ECLIPSE_OF_TWO_MUSIC);
    disco_level = 0;
    eclipse_music_level = 0;
}

static void stop_menu_audio_for_combat(void) {
    if (lobby_music_current != NULL) {
        snd_stop(lobby_music_current);
    }
    snd_stop(WINTER_JINGLE);
    if (ambient_current != NULL) {
        snd_stop(ambient_current);
    }
    music_level = 0;
    ambient_level = 0;
}

static void start_transition(double target) {
    if (t_dir != 0) {
        return;
    }
    /* A pending control never survives the screen it belongs to. */
    ui_act_reset();
    classes_swipe_reset();
    ach_scroll_reset();
    rooms_scroll_reset();
    bpass_scroll_reset();
    acct_gift_scroll_reset();
    t_target = target;
    if (transition_is_combat(game_state) && target != game_state) {
        stop_combat_audio();
    }
    ui_buttons_start_exit();
    /* The fade starts with the fast slide, rather than after content vanishes. */
    t_dir = 1;
}

static void start_action_transition(void (*action)(void)) {
    if (t_dir != 0) {
        return;
    }
    t_action = action;
    start_transition(game_state);
}

static void leave_screen(double state) {
    if (acct_open != 0) {
        acct_close();
    }
    if (state == ST_LOGIN || state == ST_PROMO || state == ST_ROOMS) {
        keyboard_hide();
    }
    if (state == ST_ONLINE) {
        chat_set_open(0);
        net_disconnect();
        event_mode = 0;
        event_t = 0;
        max_players = NET_SLOTS;
    }
    if (state == ST_BOSS) {
        boss_cleanup();
    }
    if (state == ST_SOLO || state == ST_ONLINE || state == ST_BOSS) {
        ds_gfx_gray(0);
        ds_gfx_shake(0, 0);
        save_progress();
    }
}

static double enter_screen(double state) {
    /* A transition cannot be used to bypass the required account selection.
     * Local profiles and authenticated online accounts both report status 2. */
    if (state != ST_LOGIN && net_login_status() != 2) {
        require_account_login();
        return 1;
    }
    if (state == ST_LOBBY && acct_pending == 1) {
        acct_pending = 0;
        acct_show(ACCT_MENU);
        return 1;
    }
    if (state == ST_SOLO) {
        stop_menu_audio_for_combat();
        init_game();
        return 1;
    }
    if (state == ST_BOSS) {
        stop_menu_audio_for_combat();
        init_boss_stage();
        return 1;
    }
    if (state == ST_LOGIN) {
        login_open();
        return 1;
    }
    if (state == ST_CLASSES) {
        /* Refresh live server flags on shop entry. */
        net_live_flags_refresh();
        return 1;
    }
    if (state == ST_ROOMS) {
        rooms_open();
        return 1;
    }
    if (state == ST_LEADERBOARD) {
        open_leaderboard();
        return 1;
    }
    if (state == ST_ACHIEVEMENTS) {
        ach_open();
        return 1;
    }
    if (state == ST_BPASS) {
        bpass_open();
        return 1;
    }
    if (state == ST_ONLINE) {
        if (net_is_banned(net_login_nick()) == 1) {
            banned_msg = tr_banned();
            game_state = ST_LOBBY;
            ui_nav_gen = ui_nav_gen + 1;
            press_pulses_clear();
            ui_buttons_start_enter();
            t_dir = -1;
            t_fade = 1;
            return 0;
        }
        stop_menu_audio_for_combat();
        init_online();
    }
    return 1;
}

static void update_transition(void) {
    ui_buttons_tick();
    if (t_dir == 1) {
        /* Controls no longer animate independently, so do not hold navigation
         * open for their former exit timing. */
        double fade_time = transition_duration;
        t_fade = clamp(t_fade + dt / fade_time, 0, 1);
        if (t_fade >= 1 && ui_buttons_exit_complete() == 1) {
            t_dir = 2;
        }
        return;
    }
    if (t_dir == 2) {
        if (t_action) {
            void (*action)(void) = t_action;
            t_action = NULL;
            action();
            ui_nav_gen = ui_nav_gen + 1;
            /* A new screen must not inherit a stale pressed-colour pulse. */
            press_pulses_clear();
            ui_buttons_start_enter();
            t_dir = -1;
            return;
        }
        leave_screen(game_state);
        game_state = t_target;
        ui_nav_gen = ui_nav_gen + 1;
        press_pulses_clear();
        if (enter_screen(t_target) == 1) {
            ui_buttons_start_enter();
            t_dir = -1;
        }
        return;
    }
    if (t_dir == -1) {
        double fade_time = transition_duration;
        t_fade = t_fade - dt / fade_time;
        if (t_fade <= 0) {
            t_fade = 0;
            /* Controls are already at their resting bounds after the curtain. */
            if (ui_button_phase != 1) {
                t_dir = 0;
            }
        }
    }
}

