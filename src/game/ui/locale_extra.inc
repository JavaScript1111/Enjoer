static const char *tr_top(void) {
    return "Top";
}

/* Exit notification strings. */
static const char *tr_bye_sorry(void) {
    return "Sorry that you left, good luck!";
}

static const char *tr_bye_cubes(void) {
    return "Bye, the cubes will be waiting for you!";
}

static const char *tr_bye_nick_pre(void) {
    return "Bye, ";
}

static const char *tr_bye_nick_post(void) {
    return ", good luck!";
}

/* Admin panel titles. */
static const char *tr_admin_title(void) {
    return "Content Creator Panel";
}

static const char *tr_admin_ban_protected(void) {
    return "Admin accounts cannot be banned";
}

static const char *tr_hack_root_only(void) {
    return "Only the root admin can start the H4c4k0r raid";
}

static const char *tr_skins_note_for(double cls) {
    if (cls == CLASS_ORDINARY) {
        return "Pumpkin skin is a Fortune wheel reward";
    }
    if (cls == CLASS_EBUC) {
        return "Elf skin: Battle Pass tier 3 reward";
    }
    if (cls == CLASS_ASTRA) {
        return "Skin included with Astra";
    }
    return tr_skins_need_legends();
}

