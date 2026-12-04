/* Offline first-person controls. */
static float fp_x, fp_z, fp_yaw, fp_pitch;
static int fp_level, fp_look_id = -1;
static float fp_look_x, fp_look_y;
static float fp_transition, fp_cabinet;
static int fp_transition_target, fp_cabinet_moving, fp_wire, fp_use_id = -1;
static float fp_cabinet_velocity;

static void fp_layout(void) {
    float h = (float)screen_h;
    joy.r = fmaxf(28.0f, fminf(h * 0.14f, 85.0f));
    joy.x = joy.r * 1.45f;
    joy.y = h - joy.r * 1.45f;
}
static void fp_reset(void) {
    fp_x = 0; fp_z = 1; fp_yaw = 0; fp_pitch = 0; fp_level = 0;
    fp_look_id = -1;
    fp_transition = fp_cabinet = fp_cabinet_velocity = 0;
    fp_transition_target = fp_cabinet_moving = fp_wire = 0; fp_use_id = -1;
    drop_joy();
    fp_layout();
}
static int fp_blocked(float x, float z) {
    if (fp_level == 0)
        return x > 0.40f && x < 1.50f && z > 9.75f && z < 10.95f;
    if (x > fp_cabinet - 1.30f && x < fp_cabinet + 1.30f && z > 6.80f && z < 8.25f) return 1;
    if (z > 7.75f && z < 14.25f && fabsf(x) > 0.55f) return 1;
    return (x > 2.25f && x < 3.85f && z > 5.55f && z < 7.25f) ||
           (x > -2.95f && x < -0.45f && z > 3.15f && z < 5.05f);
}
static void fp_update(void) {
    float step = (float)clamp(dt, 0, 0.05);
    if (fp_transition > 0) {
        float before = fp_transition;
        fp_transition += step;
        if (before < 0.5f && fp_transition >= 0.5f) {
            fp_level = fp_transition_target;
            fp_x = 0; fp_z = fp_level == 1 ? 1.0f : 47.0f;
        }
        if (fp_transition >= 1.0f) fp_transition = 0;
        return;
    }
    float forward = -joy.dy * 2.8f * step;
    float strafe = joy.dx * 2.8f * step;
    float cs = cosf(fp_yaw), sn = sinf(fp_yaw);
    float limit = fp_level == 0 ? 1.75f : 3.75f;
    float end = fp_level == 0 ? 47.75f : 21.75f;
    if (fp_level == 1) {
        int pushing = fp_z > 6.25f && fp_z <= 6.81f &&
            fabsf(fp_x - fp_cabinet) < 1.30f && forward * cs > 0.001f;
        if (pushing) fp_cabinet_velocity = fminf(0.65f, fp_cabinet_velocity + 2.0f * step);
        else fp_cabinet_velocity = fmaxf(0, fp_cabinet_velocity - 2.5f * step);
        float next = fminf(2.35f, fp_cabinet + fp_cabinet_velocity * step);
        if (fp_z > 6.80f && fp_z < 8.25f && fp_x > fp_cabinet + 1.30f && fp_x < next + 1.30f) {
            next = fp_cabinet; fp_cabinet_velocity = 0;
        }
        fp_cabinet = next;
        if (fp_cabinet >= 2.35f) fp_cabinet_velocity = 0;
        fp_cabinet_moving = fp_cabinet > 0;
    }
    float nx = (float)clamp(fp_x + forward * sn + strafe * cs, -limit, limit);
    float nz = (float)clamp(fp_z + forward * cs - strafe * sn, 0.25, end);
    if (fp_blocked(nx, fp_z)) nx = fp_x;
    if (fp_blocked(nx, nz)) nz = fp_z;
    fp_x = nx; fp_z = nz;
    if ((fp_level == 0 && fp_z >= 47.4f && fabsf(fp_x) < 0.65f && forward * cs > 0) ||
        (fp_level == 1 && fp_z <= 0.3f && fabsf(fp_x) < 0.65f && forward * cs < 0)) {
        fp_transition_target = 1 - fp_level;
        fp_transition = 0.00001f;
        drop_joy();
    }
}
static float fp_use_radius(void) { return fmaxf(24.0f, fminf((float)screen_h * 0.095f, 55.0f)); }
static int fp_target(float x) {
    float dx = x - fp_x, dz = 21.85f - fp_z;
    float distance = sqrtf(dx*dx + dz*dz);
    return fp_level == 1 && distance < 1.5f && distance > 0.001f &&
        (dx*sinf(fp_yaw) + dz*cosf(fp_yaw)) / distance > 0.65f;
}
static void fp_interact(void) {
    if (fp_transition > 0) return;
    if (fp_wire == 0 && fp_target(-2.0f)) fp_wire = 1;
    else if (fp_wire == 1 && fp_target(2.0f)) fp_wire = 2;
}
static void fp_draw(void) {
    fp_layout();
    ds_gfx_corridor(fp_x, fp_z, fp_yaw, fp_pitch, fp_level, fp_cabinet, fp_wire);
    if (fp_transition > 0) {
        float opacity = fp_transition < 0.5f ? fp_transition * 2 : (1 - fp_transition) * 2;
        uint32_t alpha = (uint32_t)(255.0f * fmaxf(0, fminf(1, opacity)));
        rect(0, 0, (float)screen_w, (float)screen_h, alpha << 24);
    }
    circle(joy.x, joy.y, joy.r, 0xff303030u);
    ring(joy.x, joy.y, joy.r, 2, 0xff999999u);
    circle(joy.x + joy.ox, joy.y + joy.oy, joy.r * 0.35f, 0xffd0d0d0u);
    float ur = fp_use_radius(), ux = screen_w - ur * 1.4f, uy = screen_h - ur * 1.4f;
    circle(ux, uy, ur, 0xff303030u);
    ring(ux, uy, ur, 2, 0xff999999u);
    text_scaled("USE", ux - ur * 0.65f, uy - 5, 0xffdededeu, 0.6f);
    text_scaled("ENJOER  v0.1", 16, 16, 0xffdededeu, 0.65f);
    if (fp_wire == 1) text_scaled("WIRE: CONNECT TO OTHER BUTTON", 16, 45, 0xffdededeu, 0.65f);
    else if (fp_wire == 2) text_scaled("WIRE CONNECTED", 16, 45, 0xffdededeu, 0.65f);
    else if (fp_target(-2.0f)) text_scaled("USE: TAKE WIRE", 16, 45, 0xffdededeu, 0.65f);
    if (fp_level == 1 && !fp_cabinet_moving && fp_z > 5.4f && fabsf(fp_x) < 1.5f)
        text_scaled("PUSH THE CABINET", 16, 45, 0xffccccccu, 0.65f);
}
static void fp_touch(float x, float y, int action, int id) {
    fp_layout();
    if (action == 3) { fp_look_id = fp_use_id = -1; drop_joy(); return; }
    float ur = fp_use_radius(), ux = screen_w - ur * 1.4f, uy = screen_h - ur * 1.4f;
    if (action == 0 && (x-ux)*(x-ux) + (y-uy)*(y-uy) <= ur*ur && fp_use_id == -1) {
        fp_use_id = id; fp_interact(); return;
    }
    if (id == fp_use_id) { if (action == 1) fp_use_id = -1; return; }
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
