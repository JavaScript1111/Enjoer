/* voxel_audio.c - miniaudio playback for the PC build (loose asset files).
 * The Android build packages assets inside the APK; audio there is a TODO. */
#include "voxel.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING_CONVERSION
#include "miniaudio.h"

static ma_engine gEngine;
static ma_sound gMusic;
static int gMusicReady = 0;
static int gMusicPlaying = 0;   /* 0 = lobby, 1 = battle */
static int gAudioReady = 0;
static char gBase[512];

void voxelAudioInit(const char *assetBase) {
    snprintf(gBase, sizeof(gBase), "%s", assetBase);
    size_t n = strlen(gBase);
    if (n > 0 && gBase[n - 1] != '/') { gBase[n] = '/'; gBase[n + 1] = 0; }
    if (ma_engine_init(NULL, &gEngine) != MA_SUCCESS) {
        gAudioReady = 0;
        return;
    }
    gAudioReady = 1;
    memset(&gMusic, 0, sizeof(gMusic));
}

static void musicPlay(int battle) {
    if (!gAudioReady) return;
    if (gMusicReady) { ma_sound_stop(&gMusic); ma_sound_uninit(&gMusic); gMusicReady = 0; }
    const char *track = battle ? "audio/tracks/battle.wav" : "audio/tracks/lobby.wav";
    char path[640];
    snprintf(path, sizeof(path), "%s%s", gBase, track);
    if (ma_sound_init_from_file(&gEngine, path, MA_SOUND_FLAG_STREAM, NULL, NULL, &gMusic) == MA_SUCCESS) {
        ma_sound_set_looping(&gMusic, MA_TRUE);
        ma_sound_set_volume(&gMusic, battle ? 0.8f : 0.7f);
        ma_sound_start(&gMusic);
        gMusicReady = 1;
        gMusicPlaying = battle;
    }
}

static void sfxPlay(const char *rel, float volume) {
    if (!gAudioReady) return;
    char path[640];
    snprintf(path, sizeof(path), "%s%s", gBase, rel);
    ma_engine_play_sound(&gEngine, path, NULL);
    (void)volume;
}

void voxelAudioPump(void) {
    if (!gAudioReady) return;
    int e = voxel_audio_event();
    if (e == 0) return;
    switch (e) {
        case AU_CLICK: sfxPlay("audio/sfx/click.wav", 0.7f); break;
        case AU_PUNCH_HIT: sfxPlay("audio/sfx/punch.wav", 0.8f); break;
        case AU_SWING: sfxPlay("audio/sfx/punch.wav", 0.35f); break;
        case AU_DASH: sfxPlay("audio/sfx/dash.wav", 0.8f); break;
        case AU_SUPER: sfxPlay("audio/sfx/super.wav", 0.9f); break;
        case AU_KO: sfxPlay("audio/sfx/ko.wav", 0.95f); break;
        case AU_INTRO: musicPlay(1); break;
        case AU_VICTORY: musicPlay(0); sfxPlay("audio/sfx/victory.wav", 0.9f); break;
        case AU_DEFEAT: musicPlay(0); sfxPlay("audio/sfx/defeat.wav", 0.9f); break;
        case AU_HURT: sfxPlay("audio/sfx/hurt.wav", 0.5f); break;
        default: break;
    }
}

void voxelAudioShutdown(void) {
    if (!gAudioReady) return;
    if (gMusicReady) { ma_sound_stop(&gMusic); ma_sound_uninit(&gMusic); }
    ma_engine_uninit(&gEngine);
    gAudioReady = 0;
}
