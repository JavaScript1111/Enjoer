static void enemy_start_dash(void);
static void tick_enemy_dash(void);
static void tick_dash_solo_hit(void);
static void tick_enemy_class(void);
static double enemy_threat_vector(double *out_tx, double *out_ty);
static void enemy_pick_evade_dir(double tx, double ty, double *out_dx, double *out_dy);
static double enemy_tick_class_abilities(void);
