/* Second, class-specific super actions.  They are deliberately small,
 * direct actions rather than a mode switch hidden above the ultimate pad. */

/* Normal combat pads are 60 px radius, so 51 px is exactly 15% smaller. */
static double battle_super_pad_r(void) { return 51; }

/* Class supers are text-only.  Do not bring back image glyphs on these pads. */
/* Izum borrows combat actions from every powered class: Azum (Dash), Santa
 * (Snowflake, Back), ebuC (Turret, Ball), Astra (Shield, Strike), and
 * CodeCracker (Over, Cancel). Life is deliberately excluded. */

static const char *izum_borrowed_label(void) {
    if (izum_first_ability == IZUM_BORROW_SNOW) return "Snowflake";
    if (izum_first_ability == IZUM_BORROW_BACK) return "Back";
    if (izum_first_ability == IZUM_BORROW_TURRET) return "Turret";
    if (izum_first_ability == IZUM_BORROW_BALL) return "Ball";
    if (izum_first_ability == IZUM_BORROW_SHIELD) return "Shield";
    if (izum_first_ability == IZUM_BORROW_STRIKE) return "Strike";
    if (izum_first_ability == IZUM_BORROW_OVERCLOCK) return "Over";
    if (izum_first_ability == IZUM_BORROW_CANCEL) return "Cancel";
    return "Dash";
}

static const char *super_label_for(double cls, double slot) {
    if (cls == CLASS_RUBY) return slot == 1 ? "Stone" : "Push";
    if (cls == CLASS_IZUM) return slot == 1 ? izum_borrowed_label() : "Reroll";
    if (cls == CLASS_AZUM) {
        return slot == 1 ? "Dash" : "Life";
    }
    if (cls == CLASS_SANTA) {
        return slot == 1 ? "Snowflake" : "Back";
    }
    if (cls == CLASS_EBUC) {
        return slot == 1 ? "Turret" : "Ball";
    }
    if (cls == CLASS_ASTRA) {
        return slot == 1 ? "Shield" : "Strike";
    }
    if (cls == CLASS_CODECRACKER) {
        return slot == 1 ? "Over" : "Cancel";
    }
    return "";
}

static void reset_second_super(void) {
    super2_cd = 0;
    santa_back_active = 0; santa_back_hit = 0;
    ruby_stone_t = 0;
    ruby_drain_t = 1;
    ruby_push_t = 0;
    izum_reroll_cd = 0;
    /* A battle opens with a real borrowed ability, not an empty pad. */
    izum_first_ability = rand() % IZUM_BORROW_COUNT;
}

static void tick_second_super(void) {
    ruby_push_t = tick_down(ruby_push_t);
    if (player_class == CLASS_RUBY && finished == 0 && player->hp > 0) {
        /* Spread the heal evenly over the four-second stone form. */
        double heal_dt = fmin(fmax(dt, 0), ruby_stone_t);
        player->hp = clamp(player->hp + player->max_hp * (player_level >= 1 ? 0.16 : 0.14) * heal_dt / 4.0, 0, player->max_hp);
        ruby_drain_t -= dt;
        while (ruby_drain_t <= 0 && player->hp > 0) {
            ruby_drain_t += 1;
            player->hp = clamp(player->hp - player->max_hp * 0.01,
                               ruby_stone_t > 0 ? 0.01 : 0, player->max_hp);
        }
        ruby_stone_t = tick_down(ruby_stone_t);
        if (player->hp <= 0) { death_resolve_player(); return; }
    }

    super2_cd = tick_down(super2_cd);
    azum_revive_fx_t = tick_down(azum_revive_fx_t);
    izum_reroll_cd = tick_down(izum_reroll_cd);
    if (admin_cheat_nocd() == 1) {
        super2_cd = 0;
        izum_reroll_cd = 0;
    }
}

static double izum_borrowed_shield_active(void) {
    /* Rerolling while the shield is raised must not cancel a shield which was
     * already cast.  Its timer, not the currently displayed label, owns the
     * active effect. */
    return player_class == CLASS_IZUM && astra_parry_t > 0;
}

static void izum_start_back_dash(void) {
    quick_dash_dx = -cos(player->angle);
    quick_dash_dy = -sin(player->angle);
    quick_dash_t = quick_dash_time * 0.78;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    ability_snd(BACK_DASH_SOUND);
}

static void izum_start_overclock(void) {
    codecracker_super_t = codecracker_super_time;
    codecracker_touch_cd_left = 0;
    ability_snd(OVERCLOCK_SOUND);
    ds_log("izum borrowed overclock");
}

static void izum_start_cancel_dash(void) {
    codecracker_super_t = 0;
    quick_dash_dx = cos(player->angle);
    quick_dash_dy = sin(player->angle);
    quick_dash_t = quick_dash_time * 0.62;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    ability_snd(CANCEL_SOUND);
}

static void izum_fire_first_ability(void) {
    /* A borrowed action must not start its cooldown while another movement or
     * grab lock would discard its effect. In particular, CodeCracker's Cancel
     * dash shares the quick-dash movement path with these locked states. */
    if (player_class != CLASS_IZUM || finished != 0 || super_cd > 0 || player_stun > 0 || player_freeze > 0 ||
        player_grabbed() == 1 || quick_dash_t > 0 || dash_active > 0 || player_block == 1 || astra_state != 0 ||
        pthrow_t > 0 || plates_lock_me == 1 || astra_locked() == 1) {
        queued_super = 0;
        return;
    }
    if (punch_left > 0 || punch_cd > 0 || ultimate_visual_busy() == 1) {
        queued_super = 1;
        return;
    }
    queued_super = 0;
    punch_left = 0;
    punch->active = 0;
    punch->hit = 0;
    if (izum_first_ability == IZUM_BORROW_SNOW) {
        ability_snd(SNOWFLAKE_SOUND);
        start_snowflake_now();
    } else if (izum_first_ability == IZUM_BORROW_BACK) {
        izum_start_back_dash();
    } else if (izum_first_ability == IZUM_BORROW_TURRET) {
        ability_snd(STATION_SOUND);
        place_turret();
    } else if (izum_first_ability == IZUM_BORROW_BALL) {
        if (ball_fire() == 0) {
            return;
        }
    } else if (izum_first_ability == IZUM_BORROW_SHIELD) {
        start_astra_parry_now();
    } else if (izum_first_ability == IZUM_BORROW_STRIKE) {
        start_grab_now();
    } else if (izum_first_ability == IZUM_BORROW_OVERCLOCK) {
        izum_start_overclock();
    } else if (izum_first_ability == IZUM_BORROW_CANCEL) {
        /* Match CodeCracker: Cancel is an escape from an active Overclock,
         * never a free extra dash by itself. */
        if (codecracker_super_active() == 0) {
            return;
        }
        izum_start_cancel_dash();
    } else {
        start_dash_now();
    }
    super_cd = admin_cheat_nocd() == 1 ? 0 : izum_ability_cd_time;
}

static void izum_reroll_first_ability(void) {
    if (player_class != CLASS_IZUM || finished != 0 || izum_reroll_cd > 0 || player_stun > 0 ||
        player_grabbed() == 1) return;
    /* Choose uniformly from the other borrowed kits, so each Reroll actually
     * replaces the first-pad action rather than sometimes looking unchanged. */
    int next = rand() % (IZUM_BORROW_COUNT - 1);
    if (next >= (int)izum_first_ability) next++;
    izum_first_ability = next;
    izum_reroll_cd = admin_cheat_nocd() == 1 ? 0 : izum_reroll_cd_time;
    super2_cd = izum_reroll_cd;
    queued_super = 0;
    ability_snd(current_skin() == SKIN_SPECIAL ? "void_reroll.wav" : REROLL_SOUND);
    ds_log("izum rerolled first ability to %s", izum_borrowed_label());
}

/* A backward escape uses the already collision-safe quick-dash path, but is
 * longer and has its own cooldown: it is Santa's second super, not the
 * universal quick dash. */
static void start_santa_back_dash(void) {
    if (player_class != CLASS_SANTA || finished != 0 || super2_cd > 0 || quick_dash_t > 0 || player_stun > 0 ||
        player_freeze > 0 || player_grabbed() == 1 || plates_lock_me == 1 || astra_locked() == 1 || player_block == 1) {
        return;
    }
    quick_dash_dx = -cos(player->angle);
    quick_dash_dy = -sin(player->angle);
    quick_dash_t = quick_dash_time * SANTA_BACK_DASH_SCALE;
    santa_back_active = 1; santa_back_hit = 0;
    dash_x0 = player->x; dash_y0 = player->y;
    dash_dx = quick_dash_dx; dash_dy = quick_dash_dy;
    dash_seq = floor(dash_seq) + 1; dash_pub = 0;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    super2_cd = admin_cheat_nocd() == 1 ? 0 : super_cd_time;
    punch->active = 0;
    punch->hit = 0;
    punch_left = 0;
    queued_punch = 0;
    ability_snd(BACK_DASH_SOUND);
}

/* CodeCracker may cut the overclock short in exchange for a compact escape.
 * The full overclock cooldown starts immediately, preventing a free cancel. */
static void codecracker_cancel_overclock_dash(void) {
    if (player_class != CLASS_CODECRACKER || codecracker_super_active() == 0 || finished != 0 || quick_dash_t > 0 ||
        player_stun > 0 || player_freeze > 0 || player_grabbed() == 1 || astra_locked() == 1) {
        return;
    }
    codecracker_super_t = 0;
    super_cd = admin_cheat_nocd() == 1 ? 0 : codecracker_super_cd_for(player_level);
    quick_dash_dx = cos(player->angle);
    quick_dash_dy = sin(player->angle);
    quick_dash_t = quick_dash_time * 0.62;
    quick_dash_boost_t = 0;
    quick_dash_boost_suppressed = 1;
    punch->active = 0;
    punch->hit = 0;
    punch_left = 0;
    queued_punch = 0;
    ability_snd(current_skin() == SKIN_PUPPET ? "puppet_strings.wav" : CANCEL_SOUND);
}

/* The second pad is always a specific action for the active class.  It never
 * changes the meaning of the first pad, so Astra's shield remains visible
 * while its separate strike becomes available after a successful parry. */
static void fire_super2(void) {
    if (player_class == CLASS_RUBY) {
        if (ruby_allowed() != 1 || finished != 0 || super2_cd > 0 || player_stun > 0 ||
            player_freeze > 0 || player_grabbed() == 1) return;
        super2_cd = admin_cheat_nocd() == 1 ? 0 : (player_level >= 4 ? 4 : 5);
        player->hp = clamp(player->hp - player->max_hp * (player_level >= 2 ? 0.06 : 0.08), ruby_stone_t > 0 ? 0.01 : 0, player->max_hp);
        if (player->hp <= 0) { death_resolve_player(); return; }
        ruby_push_x = player->x; ruby_push_y = player->y;
        ruby_push_dx = cos(player->angle); ruby_push_dy = sin(player->angle);
        ruby_push_t = RUBY_PUSH_BOX_TIME;
        if (game_state == ST_SOLO || game_state == ST_BOSS) ruby_deflect_projectiles(ruby_push_x, ruby_push_y);
        if (game_state == ST_ONLINE) {
            /* Fractional sequence marks a Ruby push, not a normal punch. */
            punch->active = 0; punch_left = 0;
            punch->x = player->x; punch->y = player->y;
            punch->dx = cos(player->angle); punch->dy = sin(player->angle);
            punch->shot = floor(punch->shot) + 1.5;
        } else if ((game_state == ST_SOLO || game_state == ST_BOSS) && enemy->hp > 0 &&
                   circle_hits_enemy(ruby_push_x, ruby_push_y, RUBY_PUSH_RADIUS) == 1 &&
                   ice_segment_hits(ruby_push_x, ruby_push_y, enemy->x, enemy->y, 0) == 0) {
            double parried = (class_is_astra(enemy_class) == 1 || enemy_class == CLASS_IZUM) && egrab_parry_t > 0;
            double killed = enemy_apply_damage_at(RUBY_PUSH_DAMAGE, ruby_push_x, ruby_push_y);
            if (!parried && !killed && enemy_revive_prot <= 0) {
                punch_knockback_enemy(enemy->x - player->x, enemy->y - player->y);
                enemy_push_distance = RUBY_PUSH_DISTANCE;
            }
        }
        return;
    }

    if (player_class == CLASS_IZUM) {
        izum_reroll_first_ability();
        return;
    }
    if (player_class == CLASS_AZUM) {
        azum_activate_second_life();
        return;
    }
    if (player_class == CLASS_SANTA) {
        start_santa_back_dash();
        return;
    }
    if (player_class == CLASS_EBUC) {
        ball_fire();
        return;
    }
    if (class_is_astra(player_class) == 1) {
        if (astra_state == 0 && astra_grab_ready_t > 0 && player_stun <= 0 && player_grabbed() == 0) {
            start_grab_now();
        }
        return;
    }
    if (player_class == CLASS_CODECRACKER) {
        codecracker_cancel_overclock_dash();
    }
}
