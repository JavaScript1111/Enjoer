/* Ruby's pulse redirects existing projectiles outwards without changing their
 * owner, damage, bounce count or remaining lifetime. Offline only: remote
 * shots require synchronized trajectory changes before they can be deflected. */
static int ruby_deflect_velocity(double cx, double cy, double x, double y, double r,
                                 double *vx, double *vy) {
    double dx = x - cx, dy = y - cy;
    double d = sqrt(dx * dx + dy * dy);
    double speed = sqrt(*vx * *vx + *vy * *vy);
    if (d > RUBY_PUSH_RADIUS + r || ice_segment_hits(cx, cy, x, y, 0) == 1) return 0;
    if (speed < 1e-6) return 0;
    if (d < 1e-6) { dx = -(*vx) / speed; dy = -(*vy) / speed; }
    else { dx /= d; dy /= d; }
    *vx = dx * speed;
    *vy = dy * speed;
    return 1;
}

static void ruby_deflect_gift(Gift *g, double cx, double cy) {
    if (g && g->active == 1) {
        double dx = g->dx, dy = g->dy;
        if (ruby_deflect_velocity(cx, cy, g->x, g->y, snow_radius_for(g->shot), &dx, &dy)) {
            double fwd = super_speed * g->t;
            double lat = snow_is_zigzag(g->shot) == 1 ? snow_zigzag_lateral(g->t) : 0;
            g->dx = dx; g->dy = dy;
            /* Preserve elapsed time and position even for zigzag snowflakes. */
            g->x0 = g->x - dx * fwd + dy * lat;
            g->y0 = g->y - dy * fwd - dx * lat;
        }
    }
}

static void ruby_deflect_projectiles(double x, double y) {
    int i;
    if (game_state == ST_SOLO) {
        if (enemy_ball.active == 1)
            ruby_deflect_velocity(x, y, enemy_ball.x, enemy_ball.y, BALL_RADIUS, &enemy_ball.vx, &enemy_ball.vy);
        ruby_deflect_gift(enemy_gift, x, y);
        ruby_deflect_gift(gift, x, y);
        for (i = 0; i < XMAS_MAX_BALLS; ++i) {
            XmasBall *a = &xmas_balls[i], *b = &enemy_xmas_balls[i];
            if (a->active == 1) ruby_deflect_velocity(x, y, a->x, a->y, XMAS_RADIUS, &a->vx, &a->vy);
            if (b->active == 1) ruby_deflect_velocity(x, y, b->x, b->y, XMAS_RADIUS, &b->vx, &b->vy);
        }
    } else if (game_state == ST_BOSS) {
        for (i = 0; i < BOSS_PROJ_N; ++i) {
            if (boss_proj_life[i] > 0) {
                double r = boss_proj_ball[i] == 1 ? boss_ball_radius : 10;
                ruby_deflect_velocity(x, y, boss_proj_x[i], boss_proj_y[i], r, &boss_proj_vx[i], &boss_proj_vy[i]);
            }
        }
    }
}
