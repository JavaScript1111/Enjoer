/* Offline first-person corridor. World coordinates are metres, +Z forward. */
static float fp_x, fp_z, fp_yaw, fp_time;
static int fp_look_id = -1;
static float fp_look_x;

static void fp_layout(void) {
    float h = (float)screen_h;
    joy.r = fmaxf(28.0f, fminf(h * 0.14f, 85.0f));
    joy.x = joy.r * 1.45f;
    joy.y = h - joy.r * 1.45f;
}
static void fp_reset(void) {
    fp_x = 0; fp_z = 1; fp_yaw = 0; fp_time = 0;
    fp_look_id = -1;
    drop_joy();
    fp_layout();
}
static void fp_update(void) {
    float step = (float)clamp(dt, 0, 0.05);
    float forward = -joy.dy * 2.8f * step;
    float strafe = joy.dx * 2.8f * step;
    float cs = cosf(fp_yaw), sn = sinf(fp_yaw);
    float nx = (float)clamp(fp_x + forward * sn + strafe * cs, -1.75, 1.75);
    float nz = (float)clamp(fp_z + forward * cs - strafe * sn, 0.25, 47.75);
    /* Player radius keeps the camera out of the pillar. Slide along it. */
    if (nx > 0.40f && nx < 1.50f && fp_z > 9.75f && fp_z < 10.95f) nx = fp_x;
    if (nx > 0.40f && nx < 1.50f && nz > 9.75f && nz < 10.95f) nz = fp_z;
    fp_x = nx; fp_z = nz;
    fp_time += step;
}
static void fp_draw(void) {
    fp_layout();
    ds_gfx_corridor(fp_x, fp_z, fp_yaw, fp_time);
    /* In-world scene first; HUD remains in screen space. */
    circle(joy.x, joy.y, joy.r, 0x66303a46u);
    ring(joy.x, joy.y, joy.r, 2, 0x99abb2b8u);
    circle(joy.x + joy.ox, joy.y + joy.oy, joy.r * 0.35f, 0x99d7dadau);
    text_scaled("ENJOER  v0.1", 16, 16, 0xffdededbu, 0.65f);
    text_scaled("MOVE", joy.x - joy.r * 0.45f, joy.y + joy.r + 5, 0xffb5b5b5u, 0.4f);
    text_scaled("LOOK: DRAG RIGHT", (float)screen_w * 0.68f, (float)screen_h - 25, 0xffb5b5b5u, 0.4f);
}
static void fp_touch(float x, float y, int action, int id) {
    fp_layout();
    if (action == 3) { fp_look_id = -1; drop_joy(); return; }
    if (action == 0 && x >= screen_w * 0.5f && fp_look_id == -1) {
        fp_look_id = id; fp_look_x = x; return;
    }
    if (id == fp_look_id) {
        if (action == 1) fp_look_id = -1;
        else if (action == 2) {
            fp_yaw += (x - fp_look_x) * 0.004f;
            fp_yaw = remainderf(fp_yaw, 6.2831853f);
            fp_look_x = x;
        }
        return;
    }
    joy_touch(x, y, action, id);
}
