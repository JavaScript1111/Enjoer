static int state_ready;

void game_init(AAssetManager *assets) {
    ds_set_asset_manager(assets);
    if (!state_ready) {
        state_create();
        state_ready = 1;
    }
    hide_reset();
}

void game_reset(void) {
    if (state_ready)
        state_destroy();
    snd_stop(DISCO_MUSIC);
    state_create();
    admin_cmd_reset();
    state_ready = 1;
    hide_reset();
}

void game_update(void) {
    hide_update();
}

void game_draw(Buffer *buffer) {
    (void)buffer;
    hide_draw();
}

int game_back(void) {
    return 0;
}

/* No registration, cloud saves or notifications in the offline prototype. */
void game_bye(void) {
    /* Offline mode does not create or flush a legacy account. */
}

void game_touch(float x, float y, int action, int pointer_id) {
    mouse_clicked = action == 0;
    if (action == 0) {
        ds_mouse_x = x;
        ds_mouse_y = y;
    }
    hide_touch(x, y, action, pointer_id);
}
