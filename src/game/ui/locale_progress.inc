static const char *tr_super_codecracker(void) {
    return "Overclock";
}

static const char *tr_super(void) {
    return "Snowflake";
}

static const char *tr_super_ebuc(void) {
    return "Ult";
}

static const char *tr_super_azum(void) {
    return "Dash";
}

static const char *tr_super_astra(void) {
    return "Strike";
}

static const char *tr_class_selected(void) {
    return "Selected";
}

static const char *tr_class_pick(void) {
    return "Select";
}

static const char *tr_levels(void) {
    return "Levels";
}

static const char *tr_level(void) {
    return "Level";
}

static const char *tr_level_status_open(void) {
    return "Opened";
}

static const char *tr_level_status_locked(void) {
    return "Locked";
}

static const char *tr_level_unlock_cost(double cost) {
    const char *out = "";
    out = ds_concat(ds_concat("Unlock · ", ds_num_to_string((double)(cost))), " ");
    out = ds_concat(out, tr_cups_unit());
    return out;
}

static const char *tr_class_level_effect(double cls, double n) {
    if (cls == CLASS_CODECRACKER) {
        /* CodeCracker level descriptions. */
        if (n == 1) {
            return "Overclock: contact damage +10%";
        }
        if (n == 2) {
            return "Ult: cooldown 3 s";
        }
        if (n == 3) {
            return "Ult: damage absorb 75%";
        }
    }
    if (cls == 1 && n == 1) {
        return "Second life: damage -10%";
    }
    if (cls == 1 && n == 2) {
        return "Speed +3%";
    }
    if (cls == 1 && n == 3) {
        return "Attack heals +0.1 HP";
    }
    if (cls == 2 && n == 1) {
        return "Poison tick +0.15 damage";
    }
    if (cls == 2 && n == 2) {
        return "Poison tick +0.15 damage (x2)";
    }
    if (cls == 2 && n == 3) {
        return "Poison stacks, snowflake deals damage";
    }
    if (cls == 3 && n == 1) {
        return "Turret +2 HP";
    }
    if (cls == 3 && n == 2) {
        return "Placing a turret heals +0.5 HP";
    }
    if (cls == 3 && n == 3) {
        return "Turret beam heals +0.1 HP/sec";
    }
    if (cls == 4 && n == 1) {
        return "Strike: cooldown -2 s";
    }
    if (cls == 4 && n == 2) {
        return "Strike range +15%";
    }
    if (cls == 4 && n == 3) {
        return "Strike damage +20%";
    }
    if (cls == 0 && n == 1) {
        return "Attack damage +5%";
    }
    if (cls == 0 && n == 2) {
        return "Speed +2%";
    }
    if (cls == 8 && n == 1) {
        return "Burn: contact damage +10%";
    }
    if (cls == 8 && n == 2) {
        return "Speed +3%";
    }
    if (cls == 8 && n == 3) {
        return "Attack applies burn for 2 s";
    }
    return "Attack heals +0.05 HP";
}

static const char *tr_cups_unit(void) {
    return "cups";
}

static const char *tr_candies_unit(void) {
    return "candies";
}

static const char *tr_level_locked(void) {
    return "Buy the previous level";
}

static const char *tr_level_need_cups(void) {
    return "Not enough cups for this level";
}

static const char *tr_cups(void) {
    return "Cups";
}

static const char *tr_buy_for(double cost, const char *currency) {
    const char *out = "";
    out = ds_concat(ds_concat(ds_concat("", ds_num_to_string((double)(cost))), " "), currency);
    return out;
}

static const char *tr_class_need_cups(void) {
    return "Not enough cups";
}

static const char *tr_class_need_candies(void) {
    return "Not enough candies";
}

static const char *tr_skins(void) {
    return "Skins";
}

static const char *tr_skin_normal(void) {
    return "Normal";
}

static const char *tr_skin_zombie(void) {
    return "Zombie";
}

static const char *tr_skin_astra(void) {
    return "Xastra";
}

static const char *tr_skin_astra_hint(void) {
    return "Unlocked with Astra";
}

static const char *tr_skin_elf(void) {
    return "Elf";
}

static const char *tr_skin_elf_hint(void) {
    return "Battle Pass tier 3 reward";
}

static const char *tr_skin_legends_hint(void) {
    return "Legends never die...";
}

static const char *tr_skins_need_legends(void) {
    if (language == 1) {
        return "Zombie skin: \"Legends never die...\" achievement";
    }
    return "Zombie skin: \"Legends never die...\" achievement";
}

static const char *tr_cups_reward(double amount) {
    const char *out = "";
    out = ds_concat(ds_concat("+", ds_num_to_string((double)(amount))), " Cups");
    return out;
}

/* Result label shown when a battle win had admin cheats enabled. */
static const char *tr_cups_cheated(void) {
    return "Cheats used: no Cups";
}

/* Result label shown when a battle loss had admin cheats enabled. */
static const char *tr_cups_admin(void) {
    return "Cheats used: no Cups lost";
}

/* Result label for online battles: Cups are neither awarded nor deducted. */
static const char *tr_cups_online(void) {
    return "Online: Cups do not change";
}

static const char *tr_cups_lose(double amount) {
    const char *out = "";
    out = ds_concat(ds_concat("", ds_num_to_string((double)(amount))), " Cups");
    return out;
}

static const char *tr_banned(void) {
    return "You are banned";
}

static const char *tr_promo(void) {
    return "Promo code";
}

static const char *tr_promo_title(void) {
    return "Promo code";
}

static const char *tr_promo_need_login(void) {
    return "Log in to get your own code";
}

static const char *tr_promo_enter_ph(void) {
    return "Enter a promo code...";
}

static const char *tr_promo_submit(void) {
    return "Redeem";
}

static const char *tr_promo_need_code(void) {
    return "Enter a code";
}

static const char *tr_promo_bad(void) {
    return "Invalid code";
}

static const char *tr_promo_used_msg(void) {
    return "Promo code already redeemed";
}

static const char *tr_promo_success_2027(void) {
    return ds_concat(ds_concat("+", ds_num_to_string((double)(promo_2027_cups))), " cups!");
}
