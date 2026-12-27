static void ice_reset(void);
static void ice_tick(void);
static void ice_push_point(double *px, double *py, double half);
static double ice_move_body(double *px, double *py, double half, double nx, double ny);
static void ice_move_enemy_body(double *px, double *py, double half, double nx, double ny);
static void ice_avoid_vector(double x, double y, double gx, double gy, double *vx, double *vy);
static double ice_segment_hits(double x0, double y0, double x1, double y1, double rad);
static double ice_bounce_ball(double ox, double oy, double *x, double *y, double rad, double *vx, double *vy);
static void draw_ice(void);
double ice_near_fighter(double x, double y, double gap);
static double ice_blocks_punch(double px, double py, double pdx, double pdy, double reach, double width,
                               double tx, double ty);
