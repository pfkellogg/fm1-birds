/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Patrick Kellogg (aikellogg.com). Built on fm1-base by Charles Vestal (MPL-2.0). */
/* BIG SCREEN BIRDS OF THE WORLD's sound engine: traced songs played back as whistles (birds.h). The audio path runs from RAM
 * (PLAT_RAM_CODE): it calls nothing in the flash; fastmath is forced inline; no memcpy, no % . The place's reverb is
 * BIG SCREEN SFX's: eight delay lines through a Hadamard matrix, a pre-delay and an echo off a far wall. */
#include "birds.h"
#include "plat.h"

#define AI __attribute__((always_inline))
#include <stdint.h>
static inline AI float fm_fabsf(float x);
static inline AI float fm_minf(float a, float b);
static inline AI float fm_maxf(float a, float b);
static inline AI float fm_clampf(float x, float lo, float hi);
static inline AI float fm_floorf(float x);
static inline AI float fm_exp2_nf(int32_t n, float f);
static inline AI float fm_exp2f(float x);
static inline AI float fm_expf(float x);
static inline AI float fm_log2f(float x);
static inline AI float fm_tanhf(float x);
static inline AI float fm_sin_pi(float x);
static inline AI float fm_wrap_pi(float x);
static inline AI float fm_sinf(float x);
static inline AI float fm_cosf(float x);
static inline AI float fm_tanf(float x);
static inline AI float fm_sqrtf(float x);
#include "fastmath.h"

#define SR B_SR
#define CR 16u                           /* samples a control step */
#define TWO_PI 6.2831853f

static uint32_t rs = 0x2545F491u;
static inline AI uint32_t urand(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }

#define SIN_N 512u
static float SIN_T[SIN_N + 1u];
static inline AI float sin_t(float ph)   /* ph in cycles (any) */
{
    float f = (ph - (float)(int32_t)ph) * (float)SIN_N;
    uint32_t i;
    float fr;
    if (f < 0.0f)
        f += (float)SIN_N;
    i = (uint32_t)f;
    fr = f - (float)i;
    i &= SIN_N - 1u;
    return SIN_T[i] + (SIN_T[i + 1u] - SIN_T[i]) * fr;
}

const char *const PLACE_NAME[NPLACE] = {"CLOSE UP", "FOREST", "RAINFOREST", "VALLEY", "LAKE AT NIGHT"};
typedef struct { float verb, rt60, size, damp, pre_ms, echo_ms, echo_fb, echo_mix; } place_t;
static const place_t PLACE[NPLACE] = {
    {0.00f, 0.3f, 0.4f, 9000.0f, 0.0f, 0.0f, 0.0f, 0.0f},          /* close up: the bird, nothing else */
    {0.30f, 1.4f, 1.1f, 5500.0f, 12.0f, 0.0f, 0.0f, 0.0f},         /* forest: soft, diffuse */
    {0.42f, 2.6f, 1.5f, 3800.0f, 20.0f, 0.0f, 0.0f, 0.0f},         /* rainforest: dense, long, dark */
    {0.16f, 1.8f, 1.2f, 4500.0f, 8.0f, 380.0f, 0.38f, 0.30f},      /* valley: an echo off the far side */
    {0.30f, 3.8f, 1.6f, 4200.0f, 30.0f, 260.0f, 0.22f, 0.18f},     /* lake at night: long, still, an echo off the shore */
};

/* ----------------------------------------------------------------- voices --- */
typedef struct {
    uint8_t on, id, bird, rel, once;     /* once: never loops (the sanctuary's birds) */
    float pos;                           /* frames into the song */
    float ph1, ph2;                      /* the two whistles' phases (cycles) */
    float inc1, inc2, am1, am2;          /* now: their steps a sample, their loudness */
    float gain, fade, gl, gr;
    float rate, tune, dull, wet, rel_s;  /* its own pace and pitch (x), harmonics lost to distance, its own send to the
                                          * place (a far bird: more of the place, less of the bird), its fade (s) */
} voice_t;
static voice_t vo[B_NV];
uint16_t user_p[USER_MAX];
uint8_t user_a[USER_MAX];
song_t SONG_USER = {user_p, user_a, 0, 0, 0, 0, 0};
static inline AI const song_t *song_of(uint32_t b) { return b < NBIRD ? &SONGS[b] : &SONG_USER; }

enum { CMD_PLAY = 1, CMD_STOP, CMD_ALLOFF, CMD_FADEALL };
typedef struct { uint8_t type, id, bird, once; float gain, pan, dist, rate, tune; } cmd_t;
#define NCMD 32u
static cmd_t cq[NCMD];
static volatile uint32_t cq_w, cq_r;
static bird_conf_t conf, conf_q;
static volatile uint32_t conf_seq, conf_seen;
static volatile int32_t where[256];
static uint32_t level_out, nvoices;

static cmd_t *push(uint8_t type, uint32_t id, uint32_t bird, float gain, float pan)
{
    static cmd_t spare;
    cmd_t *c;
    if (cq_w - cq_r >= NCMD)
        return &spare;
    c = &cq[cq_w & (NCMD - 1u)];
    c->type = type; c->id = (uint8_t)id; c->bird = (uint8_t)bird; c->gain = gain; c->pan = pan;
    c->once = 0; c->dist = 0.0f; c->rate = 1.0f; c->tune = 1.0f;
    return c;
}
static void post(void) { __asm__ volatile("" ::: "memory"); cq_w++; }
void bird_play(uint32_t id, uint32_t bird, uint32_t vel, float gain, float pan)
{
    float v = (float)(vel > 127u ? 127u : vel) / 127.0f;
    if (cq_w - cq_r >= NCMD) return;
    push(CMD_PLAY, id, bird, gain * (0.35f + 0.65f * v * v), pan);
    post();
}
void bird_play_far(uint32_t id, uint32_t bird, float gain, float pan, float dist, float rate, float tune)
{
    cmd_t *c;
    if (cq_w - cq_r >= NCMD) return;
    c = push(CMD_PLAY, id, bird, gain, pan);
    c->once = 1; c->dist = dist; c->rate = rate; c->tune = tune;
    post();
}
void bird_stop(uint32_t id) { if (cq_w - cq_r < NCMD) { push(CMD_STOP, id, 0, 0.0f, 0.0f); post(); } }
void bird_all_off(void) { if (cq_w - cq_r < NCMD) { push(CMD_ALLOFF, 0, 0, 0.0f, 0.0f); post(); } }
void bird_fade_all(float secs) { if (cq_w - cq_r < NCMD) { push(CMD_FADEALL, 0, 0, secs, 0.0f); post(); } }
void bird_set(const bird_conf_t *c) { conf_q = *c; __asm__ volatile("" ::: "memory"); conf_seq++; }
int32_t bird_where(uint32_t id) { return where[id & 255u]; }
uint32_t bird_level(void) { return level_out; }
uint32_t bird_voices(void) { return nvoices; }

/* ------------------------------------------------------------- the place --- */
#define FDN_N 8u
static const uint16_t FDN_BASE[FDN_N] = {1427, 1637, 1871, 2063, 2287, 2531, 2803, 3109};
#define FDN_MAXSZ 1.6f
#define FDN_CAP(i) ((uint32_t)(FDN_BASE[i] * FDN_MAXSZ) + 2u)
#define FDN_TOTAL 28800u
static int16_t fdn_buf[FDN_TOTAL] PLAT_POOL;
static uint32_t fdn_off[FDN_N], fdn_cap[FDN_N], fdn_len[FDN_N], fdn_w[FDN_N];
static float fdn_g[FDN_N], fdn_lp[FDN_N], fdn_damp;
#define PRE_N 2700u
static int16_t pre_buf[PRE_N] PLAT_POOL;
static uint32_t pre_w, pre_d;
#define ECHO_N 22000u
static int16_t echo_buf[ECHO_N] PLAT_POOL;
static uint32_t echo_w, echo_d;
static float echo_lp, bus_l[256], bus_r[256], bus_w[256], gain_now, level_pk;

static PLAT_RAM_CODE void place_apply(void)
{
    const place_t *p = &PLACE[conf.place];
    uint32_t i;
    for (i = 0; i < FDN_N; i++) {
        uint32_t len = (uint32_t)((float)FDN_BASE[i] * fm_clampf(p->size, 0.2f, FDN_MAXSZ));
        if (len >= fdn_cap[i])
            len = fdn_cap[i] - 1u;
        fdn_len[i] = len;
        fdn_g[i] = fm_exp2f(-9.966f * (float)len / (fm_maxf(p->rt60, 0.1f) * SR));
    }
    fdn_damp = 1.0f - fm_expf(-TWO_PI * p->damp / SR);
    pre_d = (uint32_t)(p->pre_ms * SR / 1000.0f) + 1u;
    if (pre_d >= PRE_N)
        pre_d = PRE_N - 1u;
    echo_d = (uint32_t)(p->echo_ms * SR / 1000.0f);
    if (echo_d >= ECHO_N)
        echo_d = ECHO_N - 1u;
}

void bird_init(void)
{
    uint32_t i, off = 0;
    for (i = 0; i < FDN_N; i++) {
        fdn_off[i] = off;
        fdn_cap[i] = FDN_CAP(i);
        off += fdn_cap[i];
    }
    for (i = 0; i <= SIN_N; i++)
        SIN_T[i] = fm_sinf(TWO_PI * (float)i / (float)SIN_N);
    for (i = 0; i < 256u; i++)
        where[i] = -1;
    conf.place = PL_FOREST;
    conf.verb = 10;
    conf.tone = 10;
    conf_q = conf;
    PLAT_FAR(place_apply)();
}

void bird_panic(void)
{
    uint32_t i;
    for (i = 0; i < B_NV; i++)
        vo[i].on = 0;
}

static inline AI float note_step(uint16_t m, float down)   /* MIDI x 256 -> cycles a sample */
{
    float semis = (float)m * (1.0f / 256.0f) - 69.0f - 12.0f * down;
    return 440.0f * fm_exp2f(semis * (1.0f / 12.0f)) * (1.0f / SR);
}

static PLAT_RAM_CODE void take_commands(void)
{
    while (cq_r != cq_w) {
        cmd_t *c = &cq[cq_r & (NCMD - 1u)];
        uint32_t i;
        if (c->type == CMD_PLAY && c->bird <= NBIRD) {
            voice_t *v = 0;
            for (i = 0; i < B_NV; i++)   /* the same key again: it starts over in its own voice */
                if (vo[i].on && vo[i].id == c->id) { v = &vo[i]; break; }
            if (!v)
                for (i = 0; i < B_NV; i++)
                    if (!vo[i].on) { v = &vo[i]; break; }
            if (!v) {                    /* all busy: the one furthest along gives way */
                float best = -1.0f;
                for (i = 0; i < B_NV; i++)
                    if (vo[i].pos > best) { best = vo[i].pos; v = &vo[i]; }
            }
            v->on = 1; v->rel = 0; v->id = c->id; v->bird = c->bird; v->pos = 0.0f;
            v->ph1 = v->ph2 = 0.0f; v->am1 = v->am2 = 0.0f; v->inc1 = v->inc2 = 0.0f;
            v->gain = c->gain; v->fade = 1.0f; v->once = c->once; v->rel_s = 0.08f;
            {
                float d = fm_clampf(c->dist, 0.0f, 1.0f);
                v->dull = 1.0f - 0.85f * d;      /* far away: the harmonics fade first */
                v->wet = 0.9f * d;
                v->rate = fm_clampf(c->rate, 0.8f, 1.25f);
                v->tune = fm_clampf(c->tune, 0.9f, 1.1f);
            }
            {
                float p = fm_clampf(c->pan, -1.0f, 1.0f);
                v->gl = fm_sqrtf(0.5f * (1.0f - p));
                v->gr = fm_sqrtf(0.5f * (1.0f + p));
                v->gl *= 1.0f - 0.55f * v->wet;  /* less of the bird itself, more of the place */
                v->gr *= 1.0f - 0.55f * v->wet;
            }
        } else if (c->type == CMD_STOP) {
            for (i = 0; i < B_NV; i++)
                if (vo[i].on && vo[i].id == c->id)
                    vo[i].rel = 1;
        } else if (c->type == CMD_ALLOFF) {
            for (i = 0; i < B_NV; i++)
                vo[i].rel = 1;
        } else if (c->type == CMD_FADEALL) {  /* a slow goodbye: each bird fades over c->gain seconds */
            for (i = 0; i < B_NV; i++)
                if (vo[i].on && !vo[i].rel) {
                    vo[i].rel = 1;
                    vo[i].rel_s = fm_clampf(c->gain, 0.08f, 10.0f);
                }
        }
        __asm__ volatile("" ::: "memory");
        cq_r++;
    }
}

static inline AI int16_t s16(float x)
{
    int32_t v = (int32_t)(x * 8192.0f);
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

/* one control step of a voice: its pitches and loudness at pos, then CR samples onto the bus */
static PLAT_RAM_CODE void voice_run(voice_t *v, float *bl, float *br, float *bw, uint32_t n, float step, float down, float tone)
{
    const song_t *s = song_of(v->bird);
    uint32_t i = (uint32_t)v->pos, k;
    float fr = v->pos - (float)i;
    float t1 = 0.0f, t2 = 0.0f, i1 = v->inc1, i2 = v->inc2, h2, h3, d1, d2, a1, a2, j1, j2;
    if (i + 1u >= s->n) {
        if (conf.loop && !v->rel && !v->once) { v->pos = 0.0f; i = 0; fr = 0.0f; }
        else { v->on = 0; return; }
    }
    {                                    /* whistle 1 */
        uint16_t p = s->p1[i], q = s->p1[i + 1u];
        if (p || q) {
            float m = p && q ? (float)p + ((float)q - (float)p) * fr : (float)(p ? p : q);
            i1 = note_step((uint16_t)m, down) * v->tune;
            t1 = ((float)s->a1[i] + ((float)s->a1[i + 1u] - (float)s->a1[i]) * fr) * (1.0f / 255.0f);
        }
    }
    if (s->p2) {                         /* whistle 2 */
        uint16_t p = s->p2[i], q = s->p2[i + 1u];
        if (p || q) {
            float m = p && q ? (float)p + ((float)q - (float)p) * fr : (float)(p ? p : q);
            i2 = note_step((uint16_t)m, down) * v->tune;
            t2 = ((float)s->a2[i] + ((float)s->a2[i + 1u] - (float)s->a2[i]) * fr) * (1.0f / 255.0f);
        }
    }
    if (v->inc1 == 0.0f) v->inc1 = i1;   /* a note starting: at its pitch at once */
    if (v->inc2 == 0.0f) v->inc2 = i2;
    /* the harmonics, as traced (tone 10), purer below, brighter above; never above 18 kHz (no aliasing) */
    h2 = (float)s->h2 * (1.0f / 255.0f) * tone * v->dull;
    h3 = (float)s->h3 * (1.0f / 255.0f) * tone * v->dull;
    if (v->rel)
        v->fade -= (float)n / (v->rel_s * SR);
    if (v->fade <= 0.0f) { v->on = 0; return; }
    t1 *= v->gain * v->fade; t2 *= v->gain * v->fade;
    d1 = (t1 - v->am1) / (float)n; d2 = (t2 - v->am2) / (float)n;
    j1 = (i1 - v->inc1) / (float)n; j2 = (i2 - v->inc2) / (float)n;
    a1 = v->am1; a2 = v->am2;
    for (k = 0; k < n; k++) {
        float x, inc;
        v->inc1 += j1; v->inc2 += j2;
        a1 += d1; a2 += d2;
        inc = v->inc1;
        v->ph1 += inc;
        if (v->ph1 > 1.0f) v->ph1 -= 1.0f;
        x = sin_t(v->ph1) * a1;
        if (inc < 0.204f) x += sin_t(2.0f * v->ph1) * a1 * h2;     /* 2 x f under 18 kHz */
        if (inc < 0.136f) x += sin_t(3.0f * v->ph1) * a1 * h3;
        if (a2 > 0.0005f || d2 > 0.0f) {
            v->ph2 += v->inc2;
            if (v->ph2 > 1.0f) v->ph2 -= 1.0f;
            x += sin_t(v->ph2) * a2;
        }
        bl[k] += x * v->gl;
        br[k] += x * v->gr;
        if (bw)
            bw[k] += x * v->wet;
    }
    v->am1 = t1; v->am2 = t2;
    v->pos += step * v->rate;
}

PLAT_RAM_CODE void bird_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i, k, c0, nv = 0;
    float gain = (float)master_q12 / 4096.0f * 8300000.0f * 0.9f;
    const place_t *pl;
    float step, down, tone, send;
    uint32_t wet = 0;
    if (conf_seq != conf_seen) {
        uint8_t old = conf.place;
        conf_seen = conf_seq;
        {                                /* (byte by byte: a struct copy would call memcpy, in the flash) */
            const volatile uint8_t *f = (const volatile uint8_t *)&conf_q;
            uint8_t *t = (uint8_t *)&conf;
            uint32_t b;
            for (b = 0; b < sizeof conf; b++)
                t[b] = f[b];
        }
        if (conf.place >= NPLACE)
            conf.place = PL_FOREST;
        if (conf.place != old)
            place_apply();
    }
    take_commands();
    if (n > 256u)
        n = 256u;
    pl = &PLACE[conf.place];
    step = (float)CR * B_FPS / SR / (float)(1u << (conf.speed > 2u ? 2u : conf.speed));
    down = (float)(conf.down > 2u ? 2u : conf.down);
    tone = (float)conf.tone * 0.1f;
    send = pl->verb * (float)conf.verb * 0.1f;
    for (i = 0; i < n; i++)
        bus_l[i] = bus_r[i] = bus_w[i] = 0.0f;
    for (k = 0; k < B_NV; k++) {
        voice_t *v = &vo[k];
        if (!v->on)
            continue;
        nv++;
        if (v->wet > 0.0f)               /* a far bird (the sanctuary's): its own send to the place, on bus_w */
            wet = 1;
        for (c0 = 0; c0 < n && v->on; c0 += CR)
            voice_run(v, bus_l + c0, bus_r + c0, v->wet > 0.0f ? bus_w + c0 : 0, n - c0 < CR ? n - c0 : CR, step, down, tone);
    }
    nvoices = nv;
    for (k = 0; k < 256u; k++)           /* where each key's song is, for the screen */
        where[k] = -1;
    for (k = 0; k < B_NV; k++)
        if (vo[k].on && song_of(vo[k].bird)->n)
            where[vo[k].id] = (int32_t)(vo[k].pos * 1000.0f / (float)song_of(vo[k].bird)->n);
    for (i = 0; i < n; i++) {
        float l = bus_l[i] * 0.6f, r = bus_r[i] * 0.6f, wl = 0.0f, wr = 0.0f, m;
        if (echo_d) {                    /* the echo */
            uint32_t rd = echo_w >= echo_d ? echo_w - echo_d : echo_w + ECHO_N - echo_d;
            float y = (float)echo_buf[rd] / 8192.0f;
            echo_lp += (y - echo_lp) * 0.35f;
            echo_buf[echo_w] = s16((l + r) * 0.5f + echo_lp * pl->echo_fb);
            l += echo_lp * pl->echo_mix;
            r += echo_lp * pl->echo_mix * 0.85f;
        } else
            echo_buf[echo_w] = 0;
        if (++echo_w >= ECHO_N)
            echo_w = 0;
        if (send > 0.0f || wet) {        /* the place: pre-delay, then 8 lines through a Hadamard matrix */
            float in, y[FDN_N], a0, a1, a2, a3, b0, b1, b2, b3;
            pre_buf[pre_w] = s16((l + r) * 0.5f * send + bus_w[i] * 0.6f * 0.5f);
            in = (float)pre_buf[pre_w >= pre_d ? pre_w - pre_d : pre_w + PRE_N - pre_d] * (1.0f / 8192.0f);
            for (k = 0; k < FDN_N; k++) {
                uint32_t rd = fdn_w[k] >= fdn_len[k] ? fdn_w[k] - fdn_len[k] : fdn_w[k] + fdn_cap[k] - fdn_len[k];
                float x = (float)fdn_buf[fdn_off[k] + rd] / 8192.0f;
                fdn_lp[k] += (x - fdn_lp[k]) * fdn_damp;
                y[k] = fdn_lp[k];
            }
            wl = (y[0] + y[2] + y[4] + y[6]) * 0.5f;
            wr = (y[1] + y[3] + y[5] + y[7]) * 0.5f;
            a0 = y[0] + y[1]; a1 = y[0] - y[1]; a2 = y[2] + y[3]; a3 = y[2] - y[3];
            b0 = y[4] + y[5]; b1 = y[4] - y[5]; b2 = y[6] + y[7]; b3 = y[6] - y[7];
            y[0] = a0 + a2; y[2] = a0 - a2; y[1] = a1 + a3; y[3] = a1 - a3;
            y[4] = b0 + b2; y[6] = b0 - b2; y[5] = b1 + b3; y[7] = b1 - b3;
            for (k = 0; k < 4u; k++) {
                float p = y[k], q = y[k + 4u];
                y[k] = (p + q) * 0.35355339f;
                y[k + 4u] = (p - q) * 0.35355339f;
            }
            for (k = 0; k < FDN_N; k++) {
                fdn_buf[fdn_off[k] + fdn_w[k]] = s16(y[k] * fdn_g[k] + in * ((k & 1u) ? -0.5f : 0.5f));
                if (++fdn_w[k] >= fdn_cap[k])
                    fdn_w[k] = 0;
            }
        } else
            pre_buf[pre_w] = 0;
        if (++pre_w >= PRE_N)
            pre_w = 0;
        l += wl;
        r += wr;
        l = fm_tanhf(l * 2.2f);          /* a soft limiter: loud, never harsh */
        r = fm_tanhf(r * 2.2f);
        m = fm_fabsf(l) > fm_fabsf(r) ? fm_fabsf(l) : fm_fabsf(r);
        if (m > level_pk)
            level_pk = m;
        gain_now += (gain - gain_now) * 0.004f;
        lr[2 * i] = (int32_t)(l * gain_now);
        lr[2 * i + 1] = (int32_t)(r * gain_now);
    }
    level_out = (uint32_t)(fm_clampf(level_pk, 0.0f, 1.0f) * 255.0f);
    level_pk *= 0.85f;
    (void)urand;
}
