#define BOSS_ABILITY_NONE 0
#define BOSS_ABILITY_SNOW 1
#define BOSS_ABILITY_BALL 2
#define BOSS_ABILITY_DASH 3
#define BOSS_ABILITY_PARRY 4
#define BOSS_ABILITY_OVERCLOCK 5

static double boss_seg_dist(double px, double py, double x1, double y1, double x2, double y2) {
    double dx = x2 - x1;
    double dy = y2 - y1;
    double len2 = dx * dx + dy * dy;
    if (len2 < 0.0001) {
        return dist(px, py, x1, y1);
    }
    double t = ((px - x1) * dx + (py - y1) * dy) / len2;
    if (t < 0) {
        t = 0;
    }
    if (t > 1) {
        t = 1;
    }
    return dist(px, py, x1 + dx * t, y1 + dy * t);
}

static void boss_tick_poison(void) {
    if (enemy->poison <= 0) {
        return;
    }
    if (enemy->poison_tick <= 0) {
        enemy->poison_tick = santa_poison_tick_interval;
    }
    enemy->poison = tick_down(enemy->poison);
    enemy->poison_tick = enemy->poison_tick - dt;
    if (enemy->poison_tick <= 0) {
        double tick_dmg = player_damage_bonus(player_santa_poison_damage_for(player_level));
        if (player_level >= 3 && enemy->poison_damage > 0) {
            tick_dmg = enemy->poison_damage;
        }
        enemy->poison = 0;
        enemy->poison_tick = 0;
        enemy->poison_damage = 0;
        if (enemy_apply_damage(tick_dmg) == 1) {
            return;
        }
    } else if (enemy->poison <= 0) {
        enemy->poison = 0;
        enemy->poison_tick = 0;
        enemy->poison_damage = 0;
    }
}

static double boss_ability_kind_of(double level) { return level - 1; }

static double boss_hp_now(void) { return boss_hp + (boss_level - 1) * 15; }

static double boss_ball_damage_now(void) {
    if (boss_stage >= 1) {
        return boss_ball_damage * boss_enrage_damage_mult;
    }
    return boss_ball_damage;
}

static void boss_setup_level(void) {
    enemy_class = CLASS_ORDINARY;
    boss_idle_tex = BOSS_TEX;
    boss_punch_tex = BOSS_PUNCH_TEX;
    boss_ability_kind = boss_ability_kind_of(boss_level);
    boss_ability_cd = 5.5;
    if (boss_level == 2) {
        enemy_class = CLASS_SANTA;
        boss_idle_tex = SANTA_TEX;
        boss_punch_tex = SANTA_PUNCH_TEX;
        boss_ability_cd = 5.0;
    } else if (boss_level == 3) {
        enemy_class = CLASS_EBUC;
        boss_idle_tex = EBUC_TEX;
        boss_punch_tex = EBUC_PUNCH_TEX;
        boss_ability_cd = 4.5;
    } else if (boss_level == 4) {
        enemy_class = CLASS_AZUM;
        boss_idle_tex = AZUM_TEX;
        boss_punch_tex = AZUM_PUNCH_TEX;
        boss_ability_cd = 5.5;
    } else if (boss_level == 5) {
        enemy_class = CLASS_ASTRA;
        boss_idle_tex = ASTRA_TEX;
        boss_punch_tex = ASTRA_PUNCH_TEX;
        boss_ability_cd = 6.0;
    } else if (boss_level == 6) {
        boss_idle_tex = ORDINARY_GOLD_TEX;
        boss_punch_tex = ORDINARY_GOLD_PUNCH_TEX;
        boss_ability_cd = 8.0;
    }
    boss_ability_t = boss_ability_cd;
}

static void boss_fire_ball(void) {
    double dx = player->x - enemy->x;
    double dy = player->y - enemy->y;
    double d = sqrt(dx * dx + dy * dy);
    if (d < 1) {
        dx = 1;
        dy = 0;
        d = 1;
    }
    double i = 0;
    while (i < BOSS_PROJ_N) {
        if (boss_proj_life[(int)i] <= 0) {
            boss_proj_life[(int)i] = boss_ball_life;
            boss_proj_x[(int)i] = enemy->x;
            boss_proj_y[(int)i] = enemy->y;
            boss_proj_vx[(int)i] = dx / d * boss_ball_speed;
            boss_proj_vy[(int)i] = dy / d * boss_ball_speed;
            boss_proj_hit[(int)i] = 0;
            boss_proj_ball[(int)i] = 1;
            boss_proj_bx[(int)i] = enemy->x;
            boss_proj_by[(int)i] = enemy->y;
            boss_shoot_t = 0.25;
            ds_log("boss rolled a ball");
            return;
        }
        i = i + 1;
    }
}

static void boss_ability_trigger(void) {
    if (boss_ability_kind == BOSS_ABILITY_SNOW) {
        enemy_start_snow();
    } else if (boss_ability_kind == BOSS_ABILITY_BALL) {
        boss_fire_ball();
        boss_shield_t = boss_shield_time;
    } else if (boss_ability_kind == BOSS_ABILITY_DASH) {
        boss_dash_t = boss_dash_time;
        boss_dash_hit = 0;
    } else if (boss_ability_kind == BOSS_ABILITY_PARRY) {
        egrab_parry_t = 1.6;
    } else if (boss_ability_kind == BOSS_ABILITY_OVERCLOCK) {
        boss_overclock_t = boss_overclock_time;
    }
}

static void boss_tick_ability(void) {
    if (boss_dash_t > 0) {
        boss_dash_t = boss_dash_t - dt;
        if (boss_dash_t < 0) {
            boss_dash_t = 0;
        }
        if (boss_dash_hit == 0 && revive_prot <= 0 &&
            dist(player->x, player->y, enemy->x, enemy->y) < enemy_half() + player_half() + 10) {
            boss_dash_hit = 1;
            if (take_damage_at(boss_dash_damage, enemy->x, enemy->y) == 1) {
                return;
            }
        }
    }
    if (boss_overclock_t > 0) {
        boss_overclock_t = tick_down(boss_overclock_t);
    }
    if (boss_shield_t > 0) {
        boss_shield_t = tick_down(boss_shield_t);
    }
    if (egrab_parry_t > 0) {
        egrab_parry_t = tick_down(egrab_parry_t);
    }
    boss_ability_t = boss_ability_t - dt;
    if (boss_ability_t <= 0) {
        boss_ability_t = boss_ability_cd;
        boss_ability_trigger();
    }
}
