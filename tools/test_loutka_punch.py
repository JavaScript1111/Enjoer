#!/usr/bin/env python3
"""Check Loutka's immediate punch-only render offset for each fighter slot."""
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
render = (ROOT / "src/game/combat/battle_render.inc").read_text(encoding="utf-8")
online = (ROOT / "src/game/combat/battle_events_input.inc").read_text(encoding="utf-8")
assert render.count("fighter_loutka_draw_angle(FLOOK_ME") == 2
assert render.count("fighter_loutka_draw_angle(FLOOK_BOT") == 2
assert online.count("fighter_loutka_draw_angle(FLOOK_REMOTE + i") == 2

harness = r'''
#define main unused_full_game_test
#include "tools/test_game_state.c"
#undef main
int main(void) {
    const double a = 1.25, turn = 0.13962634015954636;
    state_create();
    assert(strcmp(class_card_tex(CLASS_AZUM, SKIN_NORMAL), AZUM_CARD_TEX) == 0);
    assert(strcmp(class_card_tex(CLASS_AZUM, SKIN_ZOMBIE), AZUM_ZOMBIE_CARD_TEX) == 0);
    assert(strcmp(class_card_tex(CLASS_AZUM, SKIN_MEME), AZUM_MEME_AVATAR_TEX) == 0);
    death_phase = DEATH_PHASE_NONE;
    punch_left = 0;
    dash_active = 1;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_ME, LOOK_CODECRACKER_LOUTKA, a) - a) < 1e-9);
    punch_left = 1;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_ME, LOOK_CODECRACKER_LOUTKA, a) - a - turn) < 1e-9);
    assert(fabs(fighter_loutka_draw_angle(FLOOK_ME, LOOK_AZUM, a) - a) < 1e-9);
    punch_left = 0;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_ME, LOOK_CODECRACKER_LOUTKA, a) - a) < 1e-9);
    enemy->state = 2;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_BOT, LOOK_CODECRACKER_LOUTKA, a) - a - turn) < 1e-9);
    enemy->state = 0;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_BOT, LOOK_CODECRACKER_LOUTKA, a) - a) < 1e-9);
    arr_set(remote_punches, punch_fields, 1);
    assert(fabs(fighter_loutka_draw_angle(FLOOK_REMOTE + 1, LOOK_CODECRACKER_LOUTKA, a) - a - turn) < 1e-9);
    arr_set(remote_punches, punch_fields, 0);
    assert(fabs(fighter_loutka_draw_angle(FLOOK_REMOTE + 1, LOOK_CODECRACKER_LOUTKA, a) - a) < 1e-9);
    death_phase = DEATH_PHASE_STRIKE;
    death_killer = DEATH_KILLER_LOCAL;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_ME, LOOK_CODECRACKER_LOUTKA, a) - a - turn) < 1e-9);
    death_phase = DEATH_PHASE_RECOVER;
    assert(fabs(fighter_loutka_draw_angle(FLOOK_ME, LOOK_CODECRACKER_LOUTKA, a) - a) < 1e-9);
    player_class = CLASS_CODECRACKER; codecracker_skin = SKIN_PUPPET;
    punch_snd(); assert(strcmp(stub_last_snd, "puppet_punch.wav") == 0);
    dash_snd(); assert(strcmp(stub_last_snd, "puppet_strings.wav") == 0);
    codecracker_skin = SKIN_NORMAL;
    punch_snd(); assert(strcmp(stub_last_snd, "punch.wav") == 0);
    dash_snd(); assert(strcmp(stub_last_snd, "dash.wav") == 0);
    state_destroy();
    puts("Loutka punch snap: local, solo, online and finisher OK");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix="cb4-loutka-") as tmp:
    source = Path(tmp) / "test.c"
    binary = Path(tmp) / "test"
    source.write_text(harness)
    cmd = [os.environ.get("CC", "cc"), "-std=c99", "-ffunction-sections", "-fdata-sections",
           "-I", str(ROOT / "src"), "-I", str(ROOT), "-I", str(ROOT / "tools/host_test/stub"),
           str(source), "-Wl,--gc-sections", "-lm", "-o", str(binary)]
    subprocess.run(cmd, cwd=ROOT, check=True)
    subprocess.run([str(binary)], cwd=ROOT, check=True)
