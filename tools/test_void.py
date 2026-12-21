#!/usr/bin/env python3
"""Removed Void skin and legacy selection fallback."""
import os
import subprocess
import tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w=1280; screen_h=720; state_create();
    set_class_owned(CLASS_IZUM,1); player_class=CLASS_IZUM;
    void_skin_owned=void_skin_selected=1; cups=500;
    assert(!class_has_skins(CLASS_IZUM) && skin_count_for(CLASS_IZUM)==0);
    assert(!skin_valid_for_class(CLASS_IZUM,SKIN_SPECIAL));
    assert(current_skin()==SKIN_NORMAL);
    assert(class_look(CLASS_IZUM,SKIN_SPECIAL)==class_look(CLASS_IZUM,SKIN_NORMAL));
    pick_skin(1); assert(cups==500 && current_skin()==SKIN_NORMAL);
    punch_snd(); assert(strcmp(stub_last_snd,"punch.wav")==0);
    death_killer=DEATH_KILLER_REMOTE; death_killer_index=1;
    arr_set(remotes,remote_fields+10,CLASS_IZUM); arr_set(remotes,remote_fields+11,SKIN_SPECIAL);
    assert(death_killer_is_void()==0);
    state_destroy(); puts("Removed Void skin: old selections fall back safely"); return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-void-") as tmp:
    src, exe = Path(tmp)/"test.c", Path(tmp)/"test"
    src.write_text(harness)
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-ffunction-sections", "-fdata-sections",
                    "-I", str(ROOT / "src"), "-I", str(ROOT), "-I", str(ROOT / "tools/host_test/stub"),
                    str(src), "-Wl,--gc-sections", "-lm", "-o", str(exe)], cwd=ROOT, check=True)
    subprocess.run([str(exe)], cwd=ROOT, check=True)
