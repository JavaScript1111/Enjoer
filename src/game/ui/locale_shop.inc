static const char *tr_shop(void) {
    return "Shop";
}

static const char *tr_candies(void) {
    return "Candies";
}

static const char *tr_class_ordinary(void) {
    return "Ordinary";
}

static const char *tr_class_azum(void) {
    if (azum_buff_active == 1) {
        return "@z&m";
    }
    return "Azum";
}

static const char *tr_class_ordinary_desc(void) {
    return "I was the first";
}

static const char *tr_class_azum_desc(void) {
    if (azum_buff_active == 1) {
        return "Saturday-17";
    }
    return "Lived once, buried twice...";
}

static const char *tr_class_santa(void) {
    return "Santa";
}

static const char *tr_class_santa_desc(void) {
    return "It's 12:00 AM!";
}

static const char *tr_class_astra(void) {
    return "Astra";
}

static const char *tr_class_astra_desc(void) {
    return "I love you, Azum...";
}

static const char *tr_class_codecracker(void) { return "CodeCracker"; }

static const char *tr_class_codecracker_desc(void) { return "MOL Edits..."; }

static const char *tr_class_izum(void) {
    return "Izum";
}

static const char *tr_class_izum_desc(void) {
    return "Any super ability · 5 sec cooldown";
}

static const char *tr_class_ebuc(void) {
    return "ebuC";
}

static const char *tr_class_ebuc_desc(void) {
    return "Tr4pp3d";
}

static const char *tr_class_ruby(void) {
    return "Ruby";
}

static const char *tr_class_ruby_desc(void) {
    return "Burning passion · deals burn damage";
}
