static double admin_nick_equal(const char *a, const char *b) {
    if (!a || !b) {
        return 0;
    }
    int i = 0;
    while (a[i] && b[i]) {
        char ca = a[i];
        char cb = b[i];
        if (ca >= 'A' && ca <= 'Z') {
            ca = ca + ('a' - 'A');
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = cb + ('a' - 'A');
        }
        if (ca != cb) {
            return 0;
        }
        i = i + 1;
    }
    return a[i] == b[i];
}

static double meme_skin_nick(const char *nick) {
    return admin_nick_equal(nick, AZUM_MEME_PRIMARY_NICK) == 1 || admin_nick_equal(nick, QWERTY_NICK) == 1 ||
                   admin_nick_equal(nick, "USER") == 1
               ? 1
               : 0;
}

/* The primary owner remains the only full administrator.  qwerty has a
 * deliberately narrow live-event role below, never account-management or
 * moderation access. */
static double admin_slot(const char *nick) {
    return admin_nick_equal(nick, ADMIN_NICK) == 1 ? 1 : 0;
}

/* The owner and qwerty may operate every live event.  This deliberately
 * grants event launch only, never account-management or moderation access. */
static double admin_events_allowed(void) {
    if (net_login_status() != 2 || net_local_profile_active() == 1) {
        return 0;
    }
    return admin_nick_equal(net_login_nick(), ADMIN_NICK) == 1 ||
           admin_nick_equal(net_login_nick(), QWERTY_NICK) == 1;
}

/* Return 1 when signed-in player has full admin privileges. */
static double admin_playing(void) {
    if (net_login_status() != 2 || net_local_profile_active() == 1) {
        return 0;
    }
    return admin_slot(net_login_nick()) != 0 ? 1 : 0;
}

/* Return 1 when signed-in player has access to combat modifiers in CCP. */
static double admin_modifiers_allowed(void) {
    if (net_login_status() != 2 || net_local_profile_active() == 1) {
        return 0;
    }
    if (admin_nick_equal(net_login_nick(), ADMIN_NICK) == 1 ||
        admin_nick_equal(net_login_nick(), SANCH_NICK) == 1 ||
        admin_nick_equal(net_login_nick(), QWERTY_NICK) == 1 ||
        admin_nick_equal(net_login_nick(), "Efy") == 1) {
        return 1;
    }
    return 0;
}

/* Every New Year feature follows the live Christmas flag from Firebase. */
static double seasonal_content_allowed(void) { return net_christmas() == 1 ? 1 : 0; }

static double active_theme_mode(void) {
    if (theme_chosen == 0 && net_christmas() == 1) {
        return 1;
    }
    return theme_mode;
}

/* The designated event operator can launch the scripted raid too; it still
 * has no access to unrelated moderation or account commands. */
static double admin_hack_event_allowed(void) {
    return admin_events_allowed();
}

/* Gift management remains exclusive to the primary owner. */
static double admin_gifts_allowed(void) {
    if (net_login_status() != 2 || net_local_profile_active() == 1) {
        return 0;
    }
    if (admin_nick_equal(net_login_nick(), ADMIN_NICK) == 1) {
        return 1;
    }
    return 0;
}

/* New Year progression and candy awards are open to all players during the event. */
static double bpass_allowed(void) { return seasonal_content_allowed(); }
static double candy_awards_allowed(void) { return seasonal_content_allowed(); }

/* Seasonal rewards are available only while the Firebase Christmas flag is on. */
static double bpass_rewards_allowed(void) {
    return seasonal_content_allowed() == 1 ? 1 : 0;
}

/* Chat actions sign with the actor's own nick.  qwerty may sign event
 * launches but has no broader administrative identity. */
static const char *admin_nick_of(double slot) {
    (void)slot;
    if (admin_events_allowed() == 1) {
        return net_login_nick();
    }
    return ADMIN_NICK;
}

static double admin_color_of(const char *nick, double base) {
    if (admin_nick_equal(nick, ADMIN_NICK) == 1) {
        return admin_color;
    }
    if (admin_nick_equal(nick, SANCH_NICK) == 1) {
        return sanch_color;
    }
    if (admin_nick_equal(nick, QWERTY_NICK) == 1) {
        return qwerty_color;
    }
    if (admin_nick_equal(nick, "Efy") == 1) {
        return RGB(255,213,74);
    }
    return base;
}

static double admin_head_color_of(const char *nick, double base) {
    if (admin_nick_equal(nick, ADMIN_NICK) == 1) {
        return admin_head_color;
    }
    if (admin_nick_equal(nick, SANCH_NICK) == 1) {
        return sanch_head_color;
    }
    if (admin_nick_equal(nick, QWERTY_NICK) == 1) {
        return qwerty_head_color;
    }
    if (admin_nick_equal(nick, "Efy") == 1) {
        return RGB(179,136,255);
    }
    return base;
}

static double nick_shimmers(const char *nick) {
    if (admin_nick_equal(nick, ADMIN_NICK) == 1 ||
        admin_nick_equal(nick, SANCH_NICK) == 1 ||
        admin_nick_equal(nick, QWERTY_NICK) == 1 ||
        admin_nick_equal(nick, "Efy") == 1) {
        return 1;
    }
    return 0;
}
