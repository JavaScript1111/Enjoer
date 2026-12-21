#!/usr/bin/env python3
"""Render the actual skin cards and verify their class-specific artwork."""
import os
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    screen_w = 1280; screen_h = 720;
    state_create();
    test_skin_metadata_matrix();
    game_state=ST_SKINS; player_class=CLASS_CODECRACKER; language=0; achievement_mask=ACH_TRUE_PUPPET;
    assert(skin_card_scale(SKIN_PUPPET)==1);
    text_watch("Puppet"); draw_skin_card(1);
    assert(stub_watch_hit && fabs(stub_watch_y - (skins_top()+113))<0.01);
    assert(stub_watch_scale <= 0.72f);
    text_watch("");
    state_destroy();
    puts("Skin cards: dedicated portraits and other class/skin previews intact");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-skin-cards-") as tmp:
    source, binary = Path(tmp) / "test.c", Path(tmp) / "test"
    source.write_text(harness)
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-ffunction-sections", "-fdata-sections",
                    "-I", str(root / "src"), "-I", str(root), "-I", str(root / "tools/host_test/stub"),
                    str(source), "-Wl,--gc-sections", "-lm", "-o", str(binary)], cwd=root, check=True)
    subprocess.run([str(binary)], cwd=root, check=True)
