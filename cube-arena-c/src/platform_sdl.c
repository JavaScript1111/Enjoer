/*
 * Cube Arena - SDL2 platform layer (Linux / desktop).
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 * Original code written for this project; uses the system SDL2 library.
 * Build with: make sdl   (needs libsdl2-dev, see README.md)
 */
#define SDL_MAIN_HANDLED 1
#include <SDL.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "arena.h"

#define CA_W 960
#define CA_H 540

static Arena g_arena;
static uint32_t g_fb[CA_W * CA_H];

/* Tiny square-wave beeper on an SDL audio device. */
static volatile int g_tone_freq = 0;
static volatile int g_tone_left = 0;
static float g_phase = 0.0f;

static void audio_cb(void *userdata, Uint8 *stream, int len) {
    Sint16 *out = (Sint16 *)stream;
    int n = len / (int)sizeof(Sint16);
    int i;
    (void)userdata;
    for (i = 0; i < n; i++) {
        if (g_tone_left > 0 && g_tone_freq > 0) {
            float ph = g_phase;
            float v = (ph < 0.5f) ? 0.6f : -0.6f; /* square-ish blip */
            out[i] = (Sint16)(v * 12000.0f);
            g_phase += (float)g_tone_freq / 44100.0f;
            if (g_phase >= 1.0f) g_phase -= 1.0f;
            g_tone_left--;
        } else {
            out[i] = 0;
        }
    }
}

static void play_tone(int code) {
    static const int freq[9] = { 0, 220, 110, 150, 880, 660, 440, 120, 80 };
    static const int dur_ms[9] = { 0, 60, 90, 110, 90, 140, 120, 220, 160 };
    if (code < 1 || code > 8) return;
    g_phase = 0.0f;
    g_tone_freq = freq[code];
    g_tone_left = dur_ms[code] * 44100 / 1000;
}

static uint32_t poll_keys(void) {
    uint32_t keys = 0;
    const Uint8 *s = SDL_GetKeyboardState(NULL);
    if (!s) return 0;
    if (s[SDL_SCANCODE_W]) keys |= AK_W;
    if (s[SDL_SCANCODE_S]) keys |= AK_S;
    if (s[SDL_SCANCODE_A]) keys |= AK_A;
    if (s[SDL_SCANCODE_D]) keys |= AK_D;
    if (s[SDL_SCANCODE_UP]) keys |= AK_UP;
    if (s[SDL_SCANCODE_DOWN]) keys |= AK_DOWN;
    if (s[SDL_SCANCODE_LEFT]) keys |= AK_LEFT;
    if (s[SDL_SCANCODE_RIGHT]) keys |= AK_RIGHT;
    if (s[SDL_SCANCODE_SPACE]) keys |= AK_SPACE;
    if (s[SDL_SCANCODE_LSHIFT] || s[SDL_SCANCODE_RSHIFT]) keys |= AK_SHIFT;
    if (s[SDL_SCANCODE_P]) keys |= AK_P;
    if (s[SDL_SCANCODE_R]) keys |= AK_R;
    if (s[SDL_SCANCODE_H]) keys |= AK_H;
    if (s[SDL_SCANCODE_ESCAPE]) keys |= AK_ESC;
    if (s[SDL_SCANCODE_RETURN] || s[SDL_SCANCODE_KP_ENTER]) keys |= AK_ENTER;
    return keys;
}

int main(int argc, char **argv) {
    SDL_Window *win = NULL;
    SDL_Renderer *ren = NULL;
    SDL_Texture *tex = NULL;
    SDL_AudioDeviceID audio_dev = 0;
    int started = 0, attack_down = 0, quit = 0;
    float pending_dx = 0.0f, pending_dy = 0.0f;
    Uint32 last = 0;
    double acc = 0.0;
    (void)argc; (void)argv;

    memset(&g_arena, 0, sizeof(g_arena));
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow("Cube Arena", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                           CA_W, CA_H, SDL_WINDOW_RESIZABLE);
    if (!win) { SDL_Log("window: %s", SDL_GetError()); return 1; }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { SDL_Log("renderer: %s", SDL_GetError()); return 1; }
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                            SDL_TEXTUREACCESS_STREAMING, CA_W, CA_H);
    if (!tex) { SDL_Log("texture: %s", SDL_GetError()); return 1; }

    {
        SDL_AudioSpec want, have;
        memset(&want, 0, sizeof(want));
        want.freq = 44100;
        want.format = AUDIO_S16SYS;
        want.channels = 1;
        want.samples = 1024;
        want.callback = audio_cb;
        audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (audio_dev) SDL_PauseAudioDevice(audio_dev, 0);
    }

    arena_init(&g_arena, g_fb, CA_W, CA_H);
    last = SDL_GetTicks();

    while (!quit) {
        SDL_Event ev;
        Uint32 now = SDL_GetTicks();
        double dt = (double)(now - last) / 1000.0;
        last = now;
        if (dt > 0.05) dt = 0.05;
        if (dt < 0.0) dt = 0.0;

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                quit = 1;
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                if (!started) {
                    started = 1;
                    SDL_SetRelativeMouseMode(SDL_TRUE);
                    SDL_SetWindowTitle(win, "Cube Arena - click/space: hit, Esc: free mouse");
                }
                attack_down = 1;
            } else if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
                attack_down = 0;
            } else if (ev.type == SDL_MOUSEMOTION && started) {
                pending_dx += (float)ev.motion.xrel;
                pending_dy += (float)ev.motion.yrel;
            } else if (ev.type == SDL_KEYDOWN && ev.key.keysym.scancode == SDL_SCANCODE_ESCAPE && started) {
                started = 0;
                SDL_SetRelativeMouseMode(SDL_FALSE);
                SDL_SetWindowTitle(win, "Cube Arena");
            }
        }

        if (started) {
            acc += dt;
            while (acc >= 1.0 / 120.0) {
                uint32_t keys = poll_keys();
                if (attack_down) keys |= AK_MOUSEATK;
                arena_frame(&g_arena, 1.0f / 120.0f, keys, pending_dx, pending_dy);
                pending_dx = 0.0f;
                pending_dy = 0.0f;
                acc -= 1.0 / 120.0;
            }
            {
                int code;
                while ((code = arena_sfx_take(&g_arena)) != 0) play_tone(code);
            }
        } else {
            acc = 0.0;
            pending_dx = 0.0f;
            pending_dy = 0.0f;
        }

        arena_render(&g_arena);
        {
            void *pixels = NULL;
            int pitch = 0;
            if (SDL_LockTexture(tex, NULL, &pixels, &pitch) == 0) {
                int y;
                for (y = 0; y < CA_H; y++)
                    memcpy((unsigned char *)pixels + y * pitch,
                           &g_fb[y * CA_W], CA_W * sizeof(uint32_t));
                SDL_UnlockTexture(tex);
            }
        }
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        if (dt < 0.001) SDL_Delay(1);
    }

    if (audio_dev) SDL_CloseAudioDevice(audio_dev);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
