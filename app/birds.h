/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Patrick Kellogg (aikellogg.com) */
/* BIG SCREEN BIRDS OF THE WORLD's sound engine (birds.c, compiled at -O2, its audio path in RAM). Each song is a curve traced from
 * a real recording (tools/trace.py): every 5 ms the pitch and loudness of one whistle, or two when the bird sings two
 * notes at once. The engine plays it back as pure tones with a little of their harmonics, at any speed without
 * changing the pitch, in a place (forest, rainforest, valley, lake). The main loop queues (bird_play, bird_set); the
 * audio interrupt (bird_render) takes what was queued at the start of its next block. */
#pragma once
#include <stdint.h>

#define B_SR 44100.0f
#define B_NV 6u                          /* voices: six birds at once (the dawn chorus) */
#define NBIRD 27u                        /* one a key */
#define B_FPS 200.0f                     /* song frames a second (5 ms) */

typedef struct {
    const uint16_t *p1;                  /* pitch, MIDI note x 256 (0: silent) */
    const uint8_t *a1;                   /* loudness, 0 .. 255 */
    const uint16_t *p2;                  /* the second voice, or 0 */
    const uint8_t *a2;
    uint16_t n;                          /* frames */
    uint8_t h2, h3;                      /* the 2nd and 3rd harmonics, x 255 */
} song_t;
extern const song_t SONGS[NBIRD];        /* songs.c (tools/make_songs.py) */
/* YOUR BIRD: a 28th song, uploaded from FM-1 Big Screen (one whistle, up to USER_MAX frames), in RAM */
#define USER_MAX 1200u                   /* 6 s */
extern song_t SONG_USER;
extern uint16_t user_p[USER_MAX];
extern uint8_t user_a[USER_MAX];
#define B_USER NBIRD                     /* its number (the 28th) */

/* the places (ALGORITHM) */
enum { PL_CLOSE, PL_FOREST, PL_RAINFOREST, PL_VALLEY, PL_LAKE, NPLACE };
extern const char *const PLACE_NAME[NPLACE];

typedef struct {
    uint8_t speed;                       /* 0 x1, 1 x1/2, 2 x1/4 (the pitch stays) */
    uint8_t down;                        /* octaves lower: 0, 1, 2 (hear the high ones) */
    uint8_t place;                       /* PL_* */
    uint8_t verb;                        /* how much of the place, 0 .. 20 */
    uint8_t loop;                        /* sing again and again while it plays */
    uint8_t tone;                        /* 0 .. 20: pure (0) to the traced harmonics (10) and brighter (20) */
} bird_conf_t;

void bird_init(void);
void bird_set(const bird_conf_t *c);
void bird_play(uint32_t id, uint32_t bird, uint32_t vel, float gain, float pan);   /* id: who it belongs to (a key) */
/* the sanctuary's birds: gain as is (0..1), dist 0 (near) .. 1 (far: quieter, duller, more of the place), rate its pace
 * (x, 0.8 .. 1.25: the pitch stays), tune its pitch (x, 0.9 .. 1.1); never loops */
void bird_play_far(uint32_t id, uint32_t bird, float gain, float pan, float dist, float rate, float tune);
void bird_stop(uint32_t id);             /* fades it out */
void bird_fade_all(float secs);          /* every bird fades out slowly, over secs */
void bird_all_off(void);
void bird_panic(void);
void bird_render(int32_t *lr, uint32_t n, uint32_t master_q12);
int32_t bird_where(uint32_t id);         /* how far its song is, 0 .. 1000, or -1 */
uint32_t bird_level(void);               /* 0 .. 255, the output's peak lately */
uint32_t bird_voices(void);              /* voices sounding */
