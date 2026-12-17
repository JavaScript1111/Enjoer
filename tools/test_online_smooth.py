#!/usr/bin/env python3
"""Focused snapshot timing, reversal, stop and teleport tests."""
import os
import subprocess
import tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
SOURCE = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w = 1280; screen_h = 720; state_create();
    game_state = ST_ONLINE; reset_remote_smooth(); dt = 0.05;
    int b = remote_fields;
    arr_set(remotes, b + 5, 1); arr_set(remotes, b + 7, 500); arr_set(remotes, b + 8, 360);
    smooth_remotes();
    assert(rpred_vx[1] == 0 && arr_get(remotes, b + 1) == 500);
    arr_set(remotes, b + 7, 518); smooth_remotes();
    /* 18 px over 50ms, with a 60% velocity blend. */
    assert(fabs(rpred_vx[1] - 216) < 0.001);
    arr_set(remotes, b + 7, 500); smooth_remotes();
    assert(rpred_vx[1] < 0);
    for (int i = 0; i < 50; i++) smooth_remotes();
    assert(fabs(arr_get(remotes, b + 1) - 500) < 0.5);
    arr_set(remotes, b + 7, 1000); smooth_remotes();
    assert(rpred_vx[1] == 0 && arr_get(remotes, b + 1) == 1000);
    arr_set(remotes, b + 5, 0); smooth_remotes(); assert(!rpred_init[1]);
    state_destroy(); puts("online smoothing: timing, reversal, stop, teleport OK");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    p = Path(tmp); (p / 'test.c').write_text(SOURCE)
    subprocess.run([os.environ.get('CC', 'gcc'), '-std=c99', '-ffunction-sections', '-fdata-sections', '-I', str(ROOT), '-I', str(ROOT / 'src'),
                    '-I', str(ROOT / 'tools/host_test/stub'), str(p / 'test.c'), '-Wl,--gc-sections', '-lm', '-o', str(p / 'test')], check=True)
    subprocess.run([str(p / 'test')], cwd=ROOT, check=True)
