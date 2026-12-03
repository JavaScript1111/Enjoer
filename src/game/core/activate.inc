/* Deferred activation for ordinary controls.
 *
 * A button in this game never runs its command on the touch itself: the finger
 * claims the control on the way down and the command runs on the way up, while
 * the finger still rests on that very control. A finger that slides away, or a
 * touch the system cancels, never fires anything, and one release fires
 * exactly one command.
 *
 * The screen owns the numbering: `kind` must stay the same for one control and
 * must differ for every other control of the same screen. The engine keeps one
 * small table of claims, so every screen shares this rule instead of keeping
 * its own copy of it.
 */

#define UI_ACT_NONE 0
#define UI_ACT_SLOTS 4

static double ui_act_kind[UI_ACT_SLOTS];
static double ui_act_id[UI_ACT_SLOTS];

static void ui_act_reset(void) {
    double i = 0;
    while (i < UI_ACT_SLOTS) {
        ui_act_kind[(int)i] = UI_ACT_NONE;
        ui_act_id[(int)i] = -1;
        i = i + 1;
    }
}

/* Remember the control this finger landed on. */
static void ui_act_claim(double kind, double id) {
    double i = 0;
    while (i < UI_ACT_SLOTS) {
        if (ui_act_id[(int)i] == id) {
            ui_act_kind[(int)i] = kind;
            return;
        }
        i = i + 1;
    }
    i = 0;
    while (i < UI_ACT_SLOTS) {
        if (ui_act_id[(int)i] < 0) {
            ui_act_kind[(int)i] = kind;
            ui_act_id[(int)i] = id;
            return;
        }
        i = i + 1;
    }
    /* Every slot is busy: the newest finger takes the first one. */
    ui_act_kind[0] = kind;
    ui_act_id[0] = id;
}

/* Take the claim of this finger, if it still has one. */
static double ui_act_take(double id) {
    double i = 0;
    while (i < UI_ACT_SLOTS) {
        if (ui_act_id[(int)i] == id) {
            double kind = ui_act_kind[(int)i];
            double j = i;
            while (j + 1 < UI_ACT_SLOTS) {
                ui_act_kind[(int)j] = ui_act_kind[(int)(j + 1)];
                ui_act_id[(int)j] = ui_act_id[(int)(j + 1)];
                j = j + 1;
            }
            ui_act_kind[(int)(UI_ACT_SLOTS - 1)] = UI_ACT_NONE;
            ui_act_id[(int)(UI_ACT_SLOTS - 1)] = -1;
            return kind;
        }
        i = i + 1;
    }
    return UI_ACT_NONE;
}

/* The command runs only when the finger lifts on the very same control: the
 * screen tells which control lies under the release point. A claim that does
 * not match is dropped, so a second release can never fire it again. */
static double ui_act_release(double id, double kind_at_release) {
    double kind = ui_act_take(id);
    if (kind == UI_ACT_NONE) {
        return UI_ACT_NONE;
    }
    if (kind_at_release != kind) {
        return UI_ACT_NONE;
    }
    return kind;
}
