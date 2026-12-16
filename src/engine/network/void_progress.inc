/* Independent optional skin state, stored outside the legacy bitmask. */
#define VOID_PROGRESS_FILE "void_skin.dat"
static void void_progress_read(int *owned, int *selected) {
    char path[320]; FILE *f;
    *owned = *selected = 0;
    if (net_local_profile_active() == 1) local_profile_data_file_path(path, sizeof(path), VOID_PROGRESS_FILE);
    else data_file_path(path, sizeof(path), VOID_PROGRESS_FILE);
    f = fopen(path, "r");
    if (f) { (void)fscanf(f, "%d %d", owned, selected); fclose(f); }
    *owned = *owned == 1; *selected = *owned && *selected == 1;
}
static void void_progress_write(int owned, int selected) {
    char path[320], text[24];
    if (net_local_profile_active() == 1) local_profile_data_file_path(path, sizeof(path), VOID_PROGRESS_FILE);
    else data_file_path(path, sizeof(path), VOID_PROGRESS_FILE);
    snprintf(text, sizeof(text), "%d %d\n", owned == 1, owned == 1 && selected == 1);
    file_write_atomic(path, text);
}
double net_load_void_owned(void) { int o, s; void_progress_read(&o, &s); return o; }
double net_load_void_selected(void) { int o, s; void_progress_read(&o, &s); return s; }
void net_save_void_skin(double owned, double selected) {
    int o, s; void_progress_read(&o, &s);
    void_progress_write(o || owned == 1, selected == 1);
}
static void void_progress_merge_cloud(const char *json) {
    int o, s, co = num_int(json, "void_owned", -1), cs = num_int(json, "void_selected", 0);
    if (co < 0) return;
    void_progress_read(&o, &s);
    if (co == 1 && !(o && cloud_dirty_get())) void_progress_write(1, cs == 1);
}

static int void_progress_needs_cloud(const char *json) {
    int owned, selected; void_progress_read(&owned, &selected);
    return owned && (num_int(json, "void_owned", 0) != 1 ||
                     (cloud_dirty_get() && selected != num_int(json, "void_selected", 0)));
}
