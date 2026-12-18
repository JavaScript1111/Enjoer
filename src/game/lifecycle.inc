static int state_ready;

void game_init(AAssetManager *assets) {
    ds_set_asset_manager(assets);
#ifdef CB_ASYNC_LOGIN
    /* A window may be recreated while authentication is still in flight. Do
     * not start autologin or reinitialise the shared account in parallel. */
    if (login_auth_busy()) return;
#endif
    if (!state_ready) {
        state_create();
        state_ready = 1;
    }
    logic_init();
}

void game_reset(void) {
#ifdef CB_ASYNC_LOGIN
    if (login_auth_busy()) return;
#endif
    if (state_ready)
        state_destroy();
    snd_stop(DISCO_MUSIC);
    state_create();
    admin_cmd_reset();
    state_ready = 1;
}

void game_update(void) {
#ifdef CB_ASYNC_LOGIN
    if (login_auth_busy()) {
        double result;
        login_loading_time += dt;
        if (login_auth_take_result(&result))
            login_finish(result);
        return;
    }
#endif
    update_azum_buff();
    update_flash_sale();
    logic_update();
}

void game_draw(Buffer *buffer) {
    (void)buffer;
#ifdef CB_ASYNC_LOGIN
    if (login_auth_busy()) {
        draw_login_loading();
        return;
    }
#endif
    logic_draw();
}

int game_back(void) {
#ifdef CB_ASYNC_LOGIN
    if (login_auth_busy()) return 1;
#endif
    return logic_back() != 0;
}

/* Flush pending progress and roll exit notification on app stop. */
void game_bye(void) {
#ifdef CB_ASYNC_LOGIN
    if (login_auth_busy()) return;
#endif
    if (state_ready) {
        if (game_state == ST_SOLO || game_state == ST_ONLINE) {
            save_progress();
        }
        net_playtime_flush();
        net_progress_flush();
    }
    bye_notice_roll();
}

void game_touch(float x, float y, int action, int pointer_id) {
#ifdef CB_ASYNC_LOGIN
    if (login_auth_busy()) return;
#endif
    mouse_clicked = action == 0;
    if (action == 0) {
        ds_mouse_x = x;
        ds_mouse_y = y;
    }
    logic_touch((double)x, (double)y, (double)action, (double)pointer_id);
}
