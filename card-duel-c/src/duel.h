/*
 * Card Duel - an original two-player card battler in pure C99.
 * Copyright (C) 2026 Dmitry Gustenev (Dimasi4ek229). All rights reserved.
 *
 * A from-scratch port of the web card game in ../../card-game/ to a
 * native build: the same rules (24-card decks, mana crystals, shields,
 * fatigue, three AI difficulties), drawn by a software renderer into
 * a framebuffer and presented through the project's Vulkan backend
 * (Win32 window -> vkCreateWin32SurfaceKHR, embedded SPIR-V shaders).
 * No dice anywhere.
 *
 * Text uses the ComicRelief outline font (OFL 1.1, font_outlines.h).
 * All card names, texts and art shapes below are original works.
 */
#ifndef CARD_DUEL_H
#define CARD_DUEL_H

#include <stddef.h>
#include <stdint.h>

/* Card classes. */
enum {
    CC_ATTACK = 0,
    CC_SHIELD,
    CC_HEAL,
    CC_MANA,
    CC_DRAW,
    CC_BUFF,
    CC_STAR
};

/* Game phases. */
enum {
    DUEL_MENU = 0,
    DUEL_PLAYER,
    DUEL_ENEMY,
    DUEL_OVER
};

/* Difficulties. */
enum {
    DUEL_EASY = 0,
    DUEL_NORMAL,
    DUEL_HARD
};

/* Sound events: take with duel_take_sfx(), platform maps to beeps. */
enum {
    DSFX_PLAY = 0,
    DSFX_HIT,
    DSFX_SHIELD_HIT,
    DSFX_SHIELD,
    DSFX_HEAL,
    DSFX_MANA,
    DSFX_DRAW,
    DSFX_BUFF,
    DSFX_DENY,
    DSFX_TURN,
    DSFX_WIN,
    DSFX_LOSE,
    DSFX_COUNT
};

#define DUEL_DEFS 14
#define DUEL_DECK_MAX 24
#define DUEL_HAND_MAX 8
#define DUEL_PARTS 96
#define DUEL_FLOATS 16
#define DUEL_LOG_LINES 5

typedef struct {
    const char *name;
    const char *text;
    int cls;
    int cost;
    int dmg, shield, heal, mana, draw, buff;
    int count;
    int icon; /* primitive icon id, see duel.c */
} DuelCardDef;

/* Icon ids for the primitive card art. */
enum {
    DICON_BOLT = 0,
    DICON_SWORD,
    DICON_FLAME,
    DICON_FROST,
    DICON_STORM,
    DICON_SKULL,
    DICON_SHIELD,
    DICON_WALL,
    DICON_HEART,
    DICON_SPARKLE,
    DICON_CRYSTAL,
    DICON_SCROLL,
    DICON_CROSSSWORDS,
    DICON_STAR
};

typedef struct {
    int hp, max_hp;
    int shield;
    int attack_bonus;
    int mana, max_mana;
    int deck[DUEL_DECK_MAX];
    int deck_n;
    int hand[DUEL_HAND_MAX];
    int hand_n;
    int discard[DUEL_DECK_MAX];
    int discard_n;
} DuelSide;

typedef struct {
    float x, y, vx, vy, life, max_life;
    uint32_t col;
    float size;
} DuelParticle;

typedef struct {
    float x, y;
    int life; /* ticks left scaled in update */
    float t, dur;
    uint32_t col;
    char text[24];
} DuelFloater;

typedef struct {
    /* Caller-owned framebuffer, 0xAARRGGBB pixels. */
    uint32_t *fb;
    int fw, fh;

    uint32_t rng;
    int phase;
    int difficulty;
    int turn;
    int busy;          /* a card animation / enemy sequence is running */
    int muted;

    DuelSide player, enemy;
    int stats_played, stats_dealt;

    char log_lines[DUEL_LOG_LINES][128];
    int log_n;

    /* Banner ("Ваш ход", "Победа!") */
    char banner[48];
    float banner_t;

    /* Card play animation / reveal. */
    int fly_active;
    int fly_def;
    float fly_t;        /* 0..1 */
    float fly_x0, fly_y0, fly_x1, fly_y1;
    int fly_from_enemy;
    int reveal_def;     /* -1 none, else def index shown in the slot */
    float reveal_t;
    int pending_def;    /* card being played (effects not applied yet) */
    int pending_side;   /* 0 player, 1 enemy */
    int pending_applied;
    float phase_t;      /* generic timer for enemy sequencing / delays */
    int seq_step;       /* enemy turn sequencer state */

    float shake_enemy_t, shake_player_t;   /* seconds left */
    float lunge_enemy_t, lunge_player_t;   /* seconds left */
    int deny_idx;
    float deny_t;                          /* seconds left */

    DuelParticle parts[DUEL_PARTS];
    int part_cursor;
    DuelFloater floats[DUEL_FLOATS];
    int float_cursor;

    int hover_card;     /* -1 none */
    int mouse_x, mouse_y;
    int sfx_mask;

    float time;
    float over_t;       /* delay before the end overlay appears */
    int winner;         /* 0 player, 1 enemy, -1 none */
} Duel;

void duel_init(Duel *d, uint32_t *fb, int fw, int fh);
void duel_frame(Duel *d, float dt);
void duel_render(Duel *d);

void duel_mouse_move(Duel *d, int x, int y);
void duel_mouse_down(Duel *d, int x, int y);   /* left button click */
void duel_key_num(Duel *d, int idx);           /* keys 1..8 */
void duel_key_end_turn(Duel *d);               /* E */
void duel_key_confirm(Duel *d);                /* Enter */

int duel_take_sfx(Duel *d); /* bitmask of (1<<DSFX_*), cleared on take */

/* Layout getters (platform hit-testing stays in sync with the renderer;
 * the headless runner uses them to play). Rects are in framebuffer px. */
void duel_card_rect(const Duel *d, int idx, int *x, int *y, int *w, int *h);
void duel_end_turn_rect(const Duel *d, int *x, int *y, int *w, int *h);
void duel_start_rect(const Duel *d, int *x, int *y, int *w, int *h);
int duel_phase(const Duel *d);
int duel_hand_count(const Duel *d);
int duel_card_cost(const Duel *d, int idx);
int duel_player_mana(const Duel *d);

#endif /* CARD_DUEL_H */
