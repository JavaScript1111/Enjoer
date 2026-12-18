#!/usr/bin/env python3
"""Exercise Android login while a fake authentication request is stalled."""
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
fixture = (ROOT / "tools/test_game_state.c").read_text()
old = '''double net_auth(const char *url, const char *nick, const char *pass) {
    (void)url;
    (void)nick;
    (void)pass;
    return 2;
}'''
new = '''static pthread_mutex_t test_auth_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t test_auth_cond = PTHREAD_COND_INITIALIZER;
static int test_auth_release;
static double test_auth_result = 2;
double net_auth(const char *url, const char *nick, const char *pass) {
    (void)url; (void)nick; (void)pass;
    pthread_mutex_lock(&test_auth_lock);
    while (!test_auth_release) pthread_cond_wait(&test_auth_cond, &test_auth_lock);
    pthread_mutex_unlock(&test_auth_lock);
    return test_auth_result;
}'''
assert fixture.count(old) == 1
fixture = fixture.replace(old, new)
fixture = fixture.replace('int main(void) {', 'int unused_game_test_main(void) {', 1)
fixture += r'''
int net_fs_pick_import(void) { return 0; }
int net_fs_pick_export(const char *s) { (void)s; return 0; }
#define TEST_SLOT_STUB(name) double name(double slot) { (void)slot; return 0; }
TEST_SLOT_STUB(net_player_station_x)
TEST_SLOT_STUB(net_player_station_y)
TEST_SLOT_STUB(net_player_station_hp)
TEST_SLOT_STUB(net_player_station2_x)
TEST_SLOT_STUB(net_player_station2_y)
TEST_SLOT_STUB(net_player_station2_hp)
TEST_SLOT_STUB(net_player_station3_x)
TEST_SLOT_STUB(net_player_station3_y)
TEST_SLOT_STUB(net_player_station3_hp)
TEST_SLOT_STUB(net_player_dash_x)
TEST_SLOT_STUB(net_player_dash_y)
double net_banned(void) { return 0; }
int main(void) {
    struct timespec pause_time = {0, 10000000};
    state_create();
    language = 1;
    login_open();
    login_nick = "Tester";
    login_pass = "correct-password";
    login_pin2 = "";
    login_consent = 1;
    stub_pin2 = (int)pin2_hash("extra-password");
    login_do();
    assert(login_auth_busy());
    assert(!login_auth_start("Tester", "other"));
    for (int i = 0; i < 20; ++i) {
        game_update();
        game_draw(NULL);
        game_touch(10, 10, 0, 1);
        assert(game_back() == 1);
        assert(login_auth_busy());
    }
    assert(login_loading_time > 0);
    pthread_mutex_lock(&test_auth_lock);
    test_auth_release = 1;
    pthread_cond_signal(&test_auth_cond);
    pthread_mutex_unlock(&test_auth_lock);
    for (int i = 0; i < 300 && login_auth_busy(); ++i) {
        game_update();
        nanosleep(&pause_time, NULL);
    }
    assert(!login_auth_busy());
    assert(login_status == 10);
    assert(str_eq(login_error_text(), tr_login_pin2_error()) == 1);
    assert(stub_logout_calls > 0);
    assert(login_job_pass[0] == 0);
    test_auth_result = NET_ERROR;
    login_do();
    for (int i = 0; i < 300 && login_auth_busy(); ++i) {
        game_update();
        nanosleep(&pause_time, NULL);
    }
    assert(!login_auth_busy());
    assert(login_status == NET_ERROR);
    test_auth_result = NET_LOGIN_OK;
    login_pin2 = "extra-password";
    login_do();
    for (int i = 0; i < 300 && login_auth_busy(); ++i) {
        game_update();
        nanosleep(&pause_time, NULL);
    }
    assert(!login_auth_busy());
    assert(login_status == 0);
    puts("Android login remains responsive and handles missing PIN, network failure, and success");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-login-") as d:
    source = Path(d) / "test.c"
    binary = Path(d) / "test"
    source.write_text('#define _POSIX_C_SOURCE 200809L\n#include <time.h>\n' + fixture)
    for platform in ("__ANDROID__", "CB_PC"):
        cmd = [os.environ.get("CC", "cc"), "-std=c99", "-D" + platform, "-pthread", "-ffunction-sections", "-fdata-sections", "-I", str(ROOT / "src"), "-I", str(ROOT), "-I", str(ROOT / "tools/host_test/stub"), str(source), "-Wl,--gc-sections", "-lm", "-o", str(binary)]
        subprocess.run(cmd, cwd=ROOT, check=True)
        subprocess.run([str(binary)], cwd=ROOT, check=True, timeout=10)
        print(platform, "async login OK")
