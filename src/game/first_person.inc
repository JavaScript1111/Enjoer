/* Offline first-person controls. */
static float fp_x, fp_z, fp_yaw, fp_pitch;
static int fp_level, fp_look_id = -1;
static float fp_look_x, fp_look_y;

static void fp_layout(void) {
    float h = (float)screen_h;
    joy.r = fmaxf(28.0f, fminf(h * 0.14f, 85.0f));
    joy.x = joy.r * 1.45f;
    joy.y = h - joy.r * 1.45f;
}
static void fp_reset(void) {
    fp_x = 0; fp_z = 1; fp_yaw = 0; fp_pitch = 0; fp_level = 0;
    fp_look_id = -1;
    drop_joy();
    fp_layout();
}
static int fp_blocked(float x, float z) {
    if (fp_level == 0)
        return x > 0.40f && x < 1.50f && z > 9.75f && z < 10.95f;
    return (x > 2.25f && x < 3.85f && z > 5.55f && z < 7.25f) ||
           (x > -2.95f && x < -0.45f && z > 3.15f && z < 5.05f);
}
static void fp_update(void) {
    float step = (float)clamp(dt, 0, 0.05);
    float forward = -joy.dy * 2.8f * step;
    float strafe = joy.dx * 2.8f * step;
    float cs = cosf(fp_yaw), sn = sinf(fp_yaw);
    float limit = fp_level == 0 ? 1.75f : 3.75f;
    float end = fp_level == 0 ? 47.75f : 7.75f;
    float nx = (float)clamp(fp_x + forward * sn + strafe * cs, -limit, limit);
    float nz = (float)clamp(fp_z + forward * cs - strafe * sn, 0.25, end);
    if (fp_blocked(nx, fp_z)) nx = fp_x;
    if (fp_blocked(nx, nz)) nz = fp_z;
    fp_x = nx; fp_z = nz;
    if (fp_level == 0 && fp_z >= 47.4f && fabsf(fp_x) < 0.65f && forward > 0) {
        fp_level = 1;
        fp_x = 0; fp_z = 1; fp_yaw = 0; fp_pitch = 0;
        drop_joy();
    }
}
static void fp_draw(void) {
    fp_layout();
    ds_gfx_corridor(fp_x, fp_z, fp_yaw, fp_pitch, fp_level);
    circle(joy.x, joy.y, joy.r, 0xff303030u);
    ring(joy.x, joy.y, joy.r, 2, 0xff999999u);
    circle(joy.x + joy.ox, joy.y + joy.oy, joy.r * 0.35f, 0xffd0d0d0u);
    text_scaled("ENJOER  v0.1", 16, 16, 0xffdededeu, 0.65f);
}
static void fp_touch(float x, float y, int action, int id) {
    fp_layout();
    if (action == 3) { fp_look_id = -1; drop_joy(); return; }
    if (action == 0 && x >= screen_w * 0.5f && fp_look_id == -1) {
        fp_look_id = id; fp_look_x = x; fp_look_y = y; return;
    }
    if (id == fp_look_id) {
        if (action == 1) fp_look_id = -1;
        else if (action == 2) {
            fp_yaw = remainderf(fp_yaw + (x - fp_look_x) * 0.004f, 6.2831853f);
            fp_pitch = (float)clamp(fp_pitch + (fp_look_y - y) * 0.004f, -1.35, 1.35);
            fp_look_x = x; fp_look_y = y;
        }
        return;
    }
    joy_touch(x, y, action, id);
}
