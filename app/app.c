/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Patrick Kellogg (aikellogg.com). Built on fm1-base by Charles Vestal (MPL-2.0), from its
 * template. Songs traced from, and pictures made from, the recordings and photographs credited in README.md. */
/* BIG SCREEN BIRDS OF THE WORLD: 27 of the world's most beautiful bird songs, ranked, one on each key, with what a
 * birdwatcher wants to know: a picture, the names, where it lives, how rare it is, how to find it, and its stories.
 *
 *   keys      the birds, #1 (lowest key) to #27: see it, hear its song
 *   OCT- / OCT+  the bird before / after, and its song      PRESETS  look through the birds without a sound
 *   SELECT    the bird's notes, page by page: why it ranks here, where, habitat, finding it, rarity, facts
 *   ALGORITHM the place: close up, forest, rainforest, valley, lake at night
 *   KNOB 1    speed: x1, x1/2, x1/4 (the pitch stays: hear every note)    KNOB 2  octaves down (the high ones)
 *   KNOB 3    how much of the place                                       KNOB 4  tone: pure .. as traced .. bright
 *   FX        LOOP: sing again and again      REC  the song again
 *   PLAY      SANCTUARY: endless, soothing birdsong, as if you worked in a bird sanctuary (PLAY again: it fades away)
 *   SEQ       DAWN CHORUS: birds sing around you, one after another
 *   GLO       WHO IS SINGING? a bird sings, its picture hidden: press its key
 *   SEL       SOUND: SYNTH (the FM-1 sings the traced song) or REAL (FM-1 Big Screen plays the recording it was
 *             traced from, on the computer, tablet or TV: hear the difference)
 *   HOME      the ranking (all 27)            SAVE keeps the settings
 *
 * Screen (best practice for FM-1 Big Screen): flat colours, bands drawn only when they change. */
#include "fastmath.h"
#include "birds.h"
#include "photos.h"
#include "birdinfo.h"

/* ---------------------------------------------------------------- settings --- */
#define SET_MAGIC 0x42524431u            /* "BRD1" */
typedef struct {
    uint32_t magic;
    uint8_t bird, page, real, rsv;      /* real: FM-1 Big Screen plays the real recording */
    bird_conf_t c;
} settings_t;
static settings_t set;
static uint8_t set_dirty;

static void settings_defaults(void)
{
    uint32_t i;
    for (i = 0; i < sizeof set; i++)
        ((uint8_t *)&set)[i] = 0;
    set.magic = SET_MAGIC;
    set.c.place = PL_FOREST;
    set.c.verb = 10;
    set.c.tone = 10;
}
static void settings_load(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC
        || set.bird > B_USER || set.c.place >= NPLACE || set.c.speed > 2u || set.c.down > 2u || set.c.verb > 20u
        || set.c.tone > 20u || set.real > 1u)
        settings_defaults();
}

/* ------------------------------------------------------------------- state --- */
static uint8_t chorus, sanct, quiz, quiz_bird, quiz_tries, list_page, hidden;
static uint32_t chorus_next, info_t, quiz_t;
static uint32_t real_t0, real_len;       /* REAL: when the app's recording started, and how long it is (ms) */
static uint8_t real_bird;
static void sanct_start(uint32_t now);
static void sanct_stop(void);
static uint8_t sanct_place_set;          /* the sanctuary put the engine in a soft forest (set.c is not changed) */

/* REAL: ask FM-1 Big Screen for the recording (bird 1..27), or for quiet (0): F0 7D 'F' 'S' 08 n F7 */
static void real_send(uint32_t n)
{
    uint8_t m[7] = {0xF0, 0x7D, 'F', 'S', 8, (uint8_t)n, 0xF7};
    plat_sysex_send(m, 7);
}
static void sing_it(uint32_t id, uint32_t b, uint32_t vel, float gain)
{
    if (set.real) {
        real_send(b + 1u);
        real_bird = (uint8_t)b;
        real_t0 = plat_ms();
        real_len = (uint32_t)(b < NBIRD ? SONGS[b].n : SONG_USER.n) * 5u;
        (void)id; (void)vel; (void)gain;
    } else
        bird_play(id, b, vel, gain, 0.0f);
}
static uint32_t rs = 0x9E3779B9u;
static uint32_t rnd(uint32_t n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return n ? rs % n : 0; }

enum { R_HEAD = 1, R_PHOTO = 2, R_INFO = 4, R_FOOT = 8, R_ALL = 15 };
#define NPAGE 9u                         /* why, where, habitat, find, rarity, fact 1..3, size + names */
static struct {
    char msg[2][30];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint8_t redraw, msg_shown;
    int32_t seen_where;
} ui;

static void text_cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[64];
    for (i = 0; i < 29u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 29u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1600u;
    ui.redraw |= R_HEAD;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}
void app_redraw(void) { ui.redraw = R_ALL; }

static void conf_apply(void)             /* set.c to the engine, in the sanctuary's soft forest if it chose one */
{
    bird_conf_t c = set.c;
    if (sanct_place_set) {
        c.place = PL_FOREST;
        if (!c.verb)
            c.verb = 10;
    }
    bird_set(&c);
}
static void changed(uint8_t bands)
{
    set_dirty = 1;
    conf_apply();
    ui.redraw |= bands;
}
/* ------------------------------------------------------------- YOUR BIRD --- */
/* a 28th song, uploaded from FM-1 Big Screen ("Upload bird song"): traced there, sent here a frame at a time, kept in
 * the store (OBJ_USER). Its info is made here. */
#define USER_MAGIC 0x55535231u           /* "USR1" */
typedef struct {
    uint32_t magic;
    uint16_t n, sum;
    uint8_t h2, h3, rsv[2];
    char name[24];
    uint8_t d[USER_MAX * 3u];            /* each frame: pitch low, high, loudness */
} user_t;
static user_t ubuf;                      /* (the upload builds here, the store loads here) */
static char user_len[24], user_name[26];
static uint16_t up_n, up_got, up_sum;
static bird_info_t user_info = {user_name, "Tu pajaro", "uploaded with FM-1 Big Screen", user_len, "wherever you recorded it",
    "wherever you heard it", "SEL: hear your real recording in FM-1 Big Screen", "", "Yours", {"", "", ""}, ST_LC};
static void user_make_info(void)
{
    uint32_t i, t10 = (uint32_t)SONG_USER.n / 20u;   /* tenths of a second */
    for (i = 0; i < 23u && ubuf.name[i]; i++)
        user_name[i] = ubuf.name[i];
    user_name[i] = 0;
    if (!SONG_USER.n || !user_name[0]) {
        user_name[0] = 0;
        text_cat(user_name, "Your Bird");
    }
    user_len[0] = 0;
    int_text((int32_t)(t10 / 10u), user_len);
    text_cat(user_len, ".");
    {
        char d[4];
        int_text((int32_t)(t10 % 10u), d);
        text_cat(user_len, d);
    }
    text_cat(user_len, " s of song");
    user_info.why = SONG_USER.n ? "your own recording, traced and sung back by the FM-1"
                                : "nothing here yet: in FM-1 Big Screen, press Upload bird song and choose a recording";
    user_info.fact[0] = "Upload another: FM-1 Big Screen, Upload bird song";
}
static void user_apply(void)            /* ubuf -> the engine's song */
{
    uint32_t i, n = ubuf.n > USER_MAX ? USER_MAX : ubuf.n;
    SONG_USER.n = 0;                     /* (the engine stops reading it while it changes) */
    __asm__ volatile("" ::: "memory");
    for (i = 0; i < n; i++) {
        user_p[i] = (uint16_t)(ubuf.d[3u * i] | ubuf.d[3u * i + 1u] << 8);
        user_a[i] = ubuf.d[3u * i + 2u];
    }
    SONG_USER.h2 = ubuf.h2;
    SONG_USER.h3 = ubuf.h3;
    __asm__ volatile("" ::: "memory");
    SONG_USER.n = (uint16_t)n;
    user_make_info();
}
static void user_load(void)
{
    if (plat_store_load(OBJ_USER, &ubuf, sizeof ubuf) < 32 || ubuf.magic != USER_MAGIC || ubuf.n > USER_MAX)
        ubuf.n = 0;
    user_apply();
}
static const bird_info_t *info_of(uint32_t b) { return b < NBIRD ? &INFO[b] : &user_info; }
static void up_reply(uint32_t status)
{
    uint8_t m[8] = {0xF0, 0x7D, 'F', 'S', 9, 3, (uint8_t)status, 0xF7};
    plat_sysex_send(m, 8);
}
static void show(uint32_t b, int sing, uint32_t vel);
/* from FM-1 Big Screen: F0 7D 'F' 'S' 09 then 0 BEGIN n(2x7) h2 h3 name.. / 1 DATA at(2x7) frames (p 3x7, a 2x7) /
 * 2 END sum(2x7): saved, answered 09 03 status (0 saved, 1 wrong, 2 not saved) */
int app_sysex(const uint8_t *p, uint32_t n)
{
    uint32_t i;
    if (n < 6u || p[0] != 0x7Du || p[1] != 'F' || p[2] != 'S' || p[3] != 9u)
        return 0;
    if (p[4] == 0u && n >= 9u) {
        up_n = (uint16_t)(p[5] | p[6] << 7);
        if (up_n > USER_MAX) up_n = USER_MAX;
        up_got = 0; up_sum = 0;
        ubuf.magic = USER_MAGIC;
        ubuf.h2 = (uint8_t)(p[7] << 1);
        ubuf.h3 = (uint8_t)(p[8] << 1);
        for (i = 0; i < 23u && 9u + i < n; i++)
            ubuf.name[i] = (char)p[9u + i];
        ubuf.name[i] = 0;
        bird_all_off();
        app_say("YOUR BIRD", "RECEIVING...");
    } else if (p[4] == 1u && n >= 7u) {
        uint32_t at = (uint32_t)(p[5] | p[6] << 7), k = 7u;
        while (k + 5u <= n && at < up_n) {
            uint32_t pi = (uint32_t)p[k] | (uint32_t)p[k + 1u] << 7 | (uint32_t)(p[k + 2u] & 3u) << 14;
            uint32_t a = (uint32_t)p[k + 3u] | (uint32_t)(p[k + 4u] & 1u) << 7;
            ubuf.d[3u * at] = (uint8_t)pi; ubuf.d[3u * at + 1u] = (uint8_t)(pi >> 8); ubuf.d[3u * at + 2u] = (uint8_t)a;
            up_sum = (uint16_t)((up_sum + pi + a) & 0x3FFFu);
            at++; k += 5u;
            if (at > up_got) up_got = (uint16_t)at;
        }
    } else if (p[4] == 2u && n >= 7u) {
        uint16_t want = (uint16_t)(p[5] | p[6] << 7);
        if (want != up_sum || up_got != up_n) {
            up_reply(1);
            app_say("YOUR BIRD", "DID NOT ARRIVE WHOLE: AGAIN");
            return 1;
        }
        ubuf.n = up_n;
        user_apply();
        if (plat_store_save(OBJ_USER, &ubuf, (uint32_t)(ubuf.d - (uint8_t *)&ubuf) + 3u * ubuf.n) == 0) {
            up_reply(0);
            show(B_USER, 1, 100u);
            app_say("YOUR BIRD", "SAVED: OCT+ AFTER #27");
        } else {
            up_reply(2);
            app_say("YOUR BIRD", "NOT SAVED");
        }
    }
    return 1;
}

static void say_bird(uint32_t b)
{
    char t[8];
    t[0] = '#';
    int_text((int32_t)b + 1, t + 1);
    app_say(t, info_of(b)->en);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { PLAT_FAR(bird_render)(lr, n, master_q12); }
void app_panic(void) { bird_panic(); }

void app_init(void)
{
    bird_init();
    touch_on(1);                         /* velocity from the keys: a soft touch, a distant bird */
    settings_load();
    bird_set(&set.c);
    user_load();
}

/* tell FM-1 Big Screen which bird is on show, for its spyglass (0..26 the birds, 27 YOUR BIRD): F0 7D 'F' 'S' 0A b F7
   (never during the quiz: the bird is a secret until its key is pressed) */
static void announce(uint32_t b)
{
    uint8_t m[7] = {0xF0, 0x7D, 'F', 'S', 0x0A, (uint8_t)b, 0xF7};
    plat_sysex_send(m, 7);
}
/* the bird on show, and its song from the start (id: the key it belongs to) */
static void show(uint32_t b, int sing, uint32_t vel)
{
    if (b > B_USER)
        return;
    announce(b);
    if (b != set.bird || hidden) {
        set.bird = (uint8_t)b;
        set.page = 0;
        info_t = plat_ms();
        ui.redraw = R_ALL;
    }
    hidden = 0;
    if (sing)
        sing_it(b, b, vel ? vel : 100u, 1.0f);
}

static void quiz_new(void)
{
    uint32_t b = rnd(NBIRD);
    if (b == quiz_bird)
        b = (b + 1u + rnd(NBIRD - 1u)) % NBIRD;
    quiz_bird = (uint8_t)b;
    quiz_tries = 0;
    hidden = 1;
    bird_all_off();
    sing_it(100u, b, 110u, 1.0f);
    quiz_t = plat_ms();
    ui.redraw = R_ALL;
    app_say("WHO IS SINGING?", "PRESS ITS KEY");
}

static void key_down(uint32_t k, uint32_t vel)
{
    if (quiz && hidden) {
        if (k == quiz_bird) {
            show(k, 0, 0);
            app_say("YES!", INFO[k].en);
            quiz_t = plat_ms() + 2600u;  /* the next one, in a moment */
            hidden = 0;
        } else {
            quiz_tries++;
            sing_it(100u, quiz_bird, 110u, 1.0f);   /* again */
            app_say("NOT THAT ONE:", INFO[k].en);
            if (quiz_tries >= 3u) {
                show(quiz_bird, 0, 0);
                app_say("IT WAS", INFO[quiz_bird].en);
                quiz_t = plat_ms() + 3500u;
            }
        }
        return;
    }
    show(k, 1, vel);
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS && k < NBIRD; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            list_page = 0;
            key_down(k, v ? v : 100u);
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        switch (k) {
        case B_OCTDN:
        case B_OCTUP:
            list_page = 0;
            show((set.bird + (NBIRD + 1u) + (k == B_OCTUP ? 1u : NBIRD)) % (NBIRD + 1u), 1, 100u);
            say_bird(set.bird);
            break;
        case B_FX:
            set.c.loop = (uint8_t)!set.c.loop;
            changed(R_FOOT);
            app_say("LOOP", set.c.loop ? "ON" : "OFF");
            break;
        case B_REC: show(set.bird, 1, 100u); break;
        case B_SEL:
            if (sanct) sanct_stop();
            chorus = 0;
            set.real = (uint8_t)!set.real;
            bird_all_off();
            if (!set.real) real_send(0);
            real_len = 0;
            changed(R_HEAD | R_FOOT);
            app_say("SOUND", set.real ? "REAL: ON FM-1 BIG SCREEN" : "SYNTH: THE FM-1");
            break;
        case B_PLAY:
            if (set.real) { app_say("SANCTUARY", "SYNTH ONLY: PRESS SEL"); break; }
            if (!sanct) {
                if (chorus) bird_all_off();
                sanct_start(plat_ms());
            } else
                sanct_stop();
            ui.redraw = R_ALL;
            app_say("SANCTUARY", sanct ? "BIRDSONG TO WORK BY" : "FADING AWAY");
            break;
        case B_SEQ:
            if (set.real) { app_say("DAWN CHORUS", "SYNTH ONLY: PRESS SEL"); break; }
            chorus = (uint8_t)!chorus;
            if (chorus) { if (sanct) sanct_stop(); quiz = 0; chorus_next = plat_ms(); }
            else bird_all_off();
            ui.redraw |= R_FOOT;
            app_say("DAWN CHORUS", chorus ? "ON" : "OFF");
            break;
        case B_GLO:
            quiz = (uint8_t)!quiz;
            if (quiz) { chorus = 0; if (sanct) sanct_stop(); quiz_new(); }
            else { hidden = 0; bird_all_off(); ui.redraw = R_ALL; app_say("QUIZ", "OFF"); }
            break;
        case B_HOME:
            list_page = (uint8_t)!list_page;
            ui.redraw = R_ALL;
            break;
        case B_SAVE:
            if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) {
                set_dirty = 0;
                app_say("SAVED", "SETTINGS");
            } else
                app_say("SAVE", "FAILED");
            break;
        default:
            break;
        }
    }
    for (k = 0; k < NE; k++) {
        char t[24];
        if ((e = plat_enc((int)k)) == 0)
            continue;
        switch (k) {
        case EN_PRESET:
            list_page = 0;
            show((set.bird + (NBIRD + 1u) + (e > 0 ? 1u : NBIRD)) % (NBIRD + 1u), 0, 0);
            say_bird(set.bird);
            break;
        case EN_SELECT:
            set.page = (uint8_t)((set.page + NPAGE + (e > 0 ? 1u : NPAGE - 1u)) % NPAGE);
            info_t = plat_ms();
            ui.redraw |= R_INFO;
            break;
        case EN_ALGO:
            set.c.place = (uint8_t)((set.c.place + NPLACE + (e > 0 ? 1u : NPLACE - 1u)) % NPLACE);
            sanct_place_set = 0;         /* a place chosen: the sanctuary sings there */
            changed(R_FOOT);
            app_say("PLACE", PLACE_NAME[set.c.place]);
            break;
        case EN_K1:
            set.c.speed = (uint8_t)clamp((int32_t)set.c.speed + (e > 0 ? 1 : -1), 0, 2);
            changed(R_FOOT);
            app_say("SPEED", set.c.speed == 0 ? "x1" : set.c.speed == 1 ? "x1/2: SAME PITCH" : "x1/4: SAME PITCH");
            break;
        case EN_K2:
            set.c.down = (uint8_t)clamp((int32_t)set.c.down + (e > 0 ? 1 : -1), 0, 2);
            changed(R_FOOT);
            app_say("PITCH", set.c.down == 0 ? "AS SUNG" : set.c.down == 1 ? "1 OCTAVE DOWN" : "2 OCTAVES DOWN");
            break;
        case EN_K3:
            set.c.verb = (uint8_t)clamp((int32_t)set.c.verb + e, 0, 20);
            changed(R_FOOT);
            int_text((int32_t)set.c.verb * 5, t);
            text_cat(t, "%");
            app_say(PLACE_NAME[set.c.place], t);
            break;
        case EN_K4:
            set.c.tone = (uint8_t)clamp((int32_t)set.c.tone + e, 0, 20);
            changed(R_FOOT);
            app_say("TONE", set.c.tone < 5u ? "PURE" : set.c.tone < 14u ? "AS TRACED" : "BRIGHT");
            break;
        default:
            break;
        }
    }
    {
        uint32_t pkt;
        int port;
        while (plat_midi_in(&pkt, &port)) {   /* MIDI in: a note plays the bird of that key (folded onto the 27) */
            uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
            if ((st & 0xF0u) == 0x90u && d2)
                key_down((d1 + 27u * 4u - 53u) % 27u, d2);
            else if ((st & 0xF0u) == 0xC0u && d1 < NBIRD)
                show(d1, 0, 0);
        }
    }
    ui.keys = keys;
    ui.btn = btn;
    {
        uint32_t lit = (set_dirty ? 1u << B_SAVE : 0u) | (set.c.loop ? 1u << B_FX : 0u) | (sanct ? 1u << B_PLAY : 0u) | (chorus ? 1u << B_SEQ : 0u)
            | (quiz ? 1u << B_GLO : 0u) | (list_page ? 1u << B_HOME : 0u) | (set.real ? 1u << B_SEL : 0u) | btn;
        plat_glow(1);
        plat_leds(lit, keys | (hidden || set.bird >= NBIRD ? 0u : 1u << set.bird));
    }
}
void app_input_only(void) { input(); }

/* ---------------------------------------------------------------- SANCTUARY --- */
/* PLAY: endless birdsong to work by, as if the house stood in a bird sanctuary. Not a sequence: a bird sings, somewhere
 * near or far; sometimes another answers it, now and then a third joins far off; then quiet, a short while or a long one.
 * The gentle singers (the thrushes, the robin, the blackbird) come most often, the loud and harsh ones seldom and always
 * far away. Never the same bird twice running; at most three at once (CPU: half the dawn chorus's six). A seeded PRNG
 * (the moment PLAY was pressed, to the microsecond) makes every session different. */
static const uint8_t SANCT_W[NBIRD] = {    /* how often each sings, 0..10, by rank */
    8,  4,  6, 10,  6,  7,  1,  3,  5,  9,    /*  1 musician wren .. 10 andean solitaire */
   10,  5,  1,  2,  2,  9,  4,  9,  4,  8,    /* 11 hermit thrush .. 20 song thrush */
   10,  6,  3,  7, 10,  3,  8                 /* 21 blackbird .. 27 white-throated sparrow */
};
#define SANCT_N 3u                       /* at most three birds at once */
typedef struct { uint32_t t; uint8_t on, bird, slot; float gain, pan, dist; } sanct_ev_t;
static sanct_ev_t sev[SANCT_N];          /* the reply and the far-off third, waiting their turn */
static uint32_t sanct_next, sanct_quiet_until, sanct_t0;
static uint8_t sanct_last = 0xFF, sanct_now = 0xFF, sanct_slot;

static uint32_t sanct_pick(uint32_t not1, uint32_t not2)   /* a bird, by weight, neither of these */
{
    uint32_t b, tot = 0, r;
    for (b = 0; b < NBIRD; b++)
        if (b != not1 && b != not2)
            tot += SANCT_W[b];
    r = rnd(tot);
    for (b = 0; b < NBIRD; b++) {
        if (b == not1 || b == not2)
            continue;
        if (r < SANCT_W[b])
            return b;
        r -= SANCT_W[b];
    }
    return (not1 + 1u) % NBIRD;
}
static float frnd(void) { return (float)rnd(10000u) * 0.0001f; }   /* 0 .. 1 */
static float sanct_dist(uint32_t b)       /* near, middling or far; the loud and harsh ones never near */
{
    uint32_t r = rnd(100u);
    float d = r < 30u ? 0.05f + 0.25f * frnd() : r < 75u ? 0.3f + 0.35f * frnd() : 0.65f + 0.35f * frnd();
    if (SANCT_W[b] <= 3u && d < 0.6f)
        d = 0.6f + 0.4f * frnd();
    return d;
}
static uint32_t sanct_ms(uint32_t b)      /* how long its song lasts, at this speed */
{
    return (uint32_t)SONGS[b].n * 5u << (set.c.speed > 2u ? 2u : set.c.speed);
}
static void sanct_sing(uint32_t slot, uint32_t b, float gain, float pan, float dist)
{
    float rate = 0.94f + 0.12f * frnd();                       /* no bird sings it the same way twice */
    float tune = 1.0f + (frnd() - 0.5f) * 0.024f;              /* +-20 cents: another bird of the kind */
    bird_play_far(210u + slot, b, gain, pan, dist, rate, tune);
    sanct_last = (uint8_t)b;
    sanct_now = (uint8_t)b;
    sanct_slot = (uint8_t)slot;
    if (!list_page && !quiz)
        show(b, 0, 0);
    ui.redraw |= R_FOOT;
}
static void sanct_start(uint32_t now)
{
    uint32_t i;
    rs ^= plat_ticks24() * 2654435761u ^ now * 40503u;          /* this session's own birds */
    if (!rs)
        rs = 0x9E3779B9u;
    for (i = 0; i < 8u; i++)
        (void)rnd(2u);
    for (i = 0; i < SANCT_N; i++)
        sev[i].on = 0;
    sanct = 1;
    chorus = 0;
    quiz = 0;
    hidden = 0;
    sanct_last = sanct_now = 0xFF;
    sanct_t0 = now;
    sanct_next = now + 700u;             /* the first bird, in a moment */
    sanct_quiet_until = 0;
    sanct_place_set = 0;
    if (set.c.place == PL_CLOSE || set.c.verb == 0u) {   /* no place chosen: a soft forest (not saved) */
        sanct_place_set = 1;
        conf_apply();
    }
}
static void sanct_stop(void)
{
    sanct = 0;
    sanct_now = 0xFF;
    bird_fade_all(3.0f);                 /* they fade away, gently */
    if (sanct_place_set) {
        sanct_place_set = 0;
        conf_apply();
    }
}
static void sanct_tick(uint32_t now)
{
    uint32_t i, a, end;
    for (i = 0; i < SANCT_N; i++)        /* a reply, or a far-off third, whose time has come */
        if (sev[i].on && (int32_t)(now - sev[i].t) >= 0) {
            sev[i].on = 0;
            sanct_sing(sev[i].slot, sev[i].bird, sev[i].gain, sev[i].pan, sev[i].dist);
        }
    if (sanct_now != 0xFF && bird_voices() == 0u && (int32_t)(now - sanct_quiet_until) >= 0) {
        sanct_now = 0xFF;                /* quiet: the screen says so */
        ui.redraw |= R_FOOT;
    }
    if ((int32_t)(now - sanct_next) < 0)
        return;
    {                                    /* the next bird */
        float d = sanct_dist(a = sanct_pick(sanct_last, 0xFFu));
        float pan = (frnd() * 2.0f - 1.0f) * (0.85f - 0.35f * d);  /* the far ones nearer the middle */
        uint32_t len = sanct_ms(a), at;
        sanct_sing(0, a, 0.62f * (1.0f - 0.55f * d), pan, d);
        end = now + len;
        if (rnd(100u) < 24u) {           /* another answers it, from elsewhere */
            uint32_t b = sanct_pick(a, 0xFFu);
            float db = sanct_dist(b);
            at = now + len * (55u + rnd(45u)) / 100u + 300u + rnd(1400u);
            sev[0].on = 1; sev[0].t = at; sev[0].bird = (uint8_t)b; sev[0].slot = 1;
            sev[0].dist = db;
            sev[0].gain = 0.62f * (1.0f - 0.55f * db);
            sev[0].pan = (pan > 0.0f ? -1.0f : 1.0f) * (0.25f + 0.55f * frnd());
            if (at + sanct_ms(b) > end)
                end = at + sanct_ms(b);
            if (rnd(100u) < 18u) {       /* and, now and then, a third, far off */
                uint32_t c = sanct_pick(a, b);
                at = now + 600u + rnd(len + 1500u);
                sev[1].on = 1; sev[1].t = at; sev[1].bird = (uint8_t)c; sev[1].slot = 2;
                sev[1].dist = 0.75f + 0.25f * frnd();
                sev[1].gain = 0.62f * (1.0f - 0.55f * sev[1].dist);
                sev[1].pan = (frnd() * 2.0f - 1.0f) * 0.5f;
                if (at + sanct_ms(c) > end)
                    end = at + sanct_ms(c);
            }
        }
        sanct_quiet_until = end;
        if (now - sanct_t0 > 60000u && rnd(100u) < 9u)   /* a long quiet spell (not in the first minute): the forest breathing */
            sanct_next = end + 15000u + rnd(10000u);
        else                             /* 1.5 .. 9 s, most often in between */
            sanct_next = end + 1500u + (rnd(3751u) + rnd(3751u));
    }
}

/* the dawn chorus: now and then another bird, somewhere around you; the screen follows the singer */
static void chorus_tick(uint32_t now)
{
    if (!chorus || (int32_t)(now - chorus_next) < 0)
        return;
    {
        uint32_t b = rnd(NBIRD);
        float pan = ((float)rnd(1000u) / 500.0f) - 1.0f;
        bird_play(200u + rnd(6u), b, 60u + rnd(60u), 0.8f, pan);
        if (!list_page)
            show(b, 0, 0);
        chorus_next = now + 1400u + rnd(3600u);
    }
}

/* how far the song is (0 .. 1000, or -1): the FM-1's own, or REAL's from the clock */
static int32_t real_where(void)
{
    if (set.real) {
        uint32_t t = plat_ms() - real_t0;
        if (!real_len || t >= real_len + 300u)
            return -1;
        return (int32_t)(t >= real_len ? 1000u : t * 1000u / real_len);
    }
    if (sanct && sanct_now == set.bird)  /* the sanctuary's singer: its own voice */
        return bird_where(210u + sanct_slot);
    return bird_where(hidden ? 100u : set.bird);
}

/* ------------------------------------------------------------------ screen --- */
#define C_BG RGB(14, 20, 16)
#define C_PANEL RGB(24, 34, 27)
#define C_GOLD RGB(240, 200, 90)
#define C_CREAM RGB(240, 236, 220)
#define C_SOFT RGB(150, 160, 150)
#define C_LEAF RGB(110, 200, 120)
static uint16_t status_ink(uint32_t s)
{
    return s == ST_LC ? RGB(70, 170, 90) : s == ST_NT ? RGB(170, 200, 60) : s == ST_VU ? RGB(240, 160, 40)
         : s == ST_EN ? RGB(230, 80, 40) : RGB(200, 30, 40);
}
static const char *const STATUS_NAME[5] = {"LEAST CONCERN", "NEAR THREATENED", "VULNERABLE", "ENDANGERED", "CRITICALLY ENDANGERED"};

/* words wrapped into a box: lines of at most w px, from y, every lh px, at most n lines; returns the lines used */
static int32_t wrap(int32_t x, int32_t y, int32_t w, int32_t lh, int32_t n, const felucca_font_t *f, const char *s, uint16_t c)
{
    char line[64];
    int32_t used = 0;
    while (*s && used < n) {
        uint32_t len = 0, cut = 0, i;
        while (s[len] && len < 63u) {
            char t[64];
            for (i = 0; i <= len; i++)
                t[i] = s[i];
            t[len + 1u] = 0;
            if (text_w(f, t) > w)
                break;
            if (s[len] == ' ')
                cut = len;
            len++;
        }
        if (s[len] && cut)
            len = cut;
        for (i = 0; i < len; i++)
            line[i] = s[i];
        line[len] = 0;
        cv_text(x, y + used * lh, f, line, c);
        used++;
        s += len;
        while (*s == ' ')
            s++;
    }
    return used;
}

static void draw_head(void)
{
    uint32_t now = plat_ms();
    cv_begin(240, 24, C_BG);
    if (now < ui.msg_until) {
        int32_t w = text_w(&FONT_XS, ui.msg[0]) + 6 + text_w(&FONT_XS, ui.msg[1]);
        int32_t x0 = (240 - w) / 2 > 2 ? (240 - w) / 2 : 2;
        x0 = cv_text(x0, 5, &FONT_XS, ui.msg[0], C_GOLD);
        cv_text(x0 + 6, 5, &FONT_XS, ui.msg[1], C_CREAM);
    } else if (list_page) {
        cv_text(6, 5, &FONT_XS, "THE RANKING: MOST EXOTIC AND BEAUTIFUL", C_GOLD);
    } else if (hidden) {
        cv_text(6, 3, &FONT_B, "WHO IS SINGING?", C_GOLD);
    } else {
        char t[8];
        t[0] = '#';
        int_text((int32_t)set.bird + 1, t + 1);
        cv_rect(0, 0, 34, 24, set.bird == B_USER ? C_GOLD : status_ink(INFO[set.bird].status));
        cv_text(17 - text_w(&FONT_B, t) / 2, 3, &FONT_B, t, RGB(10, 16, 12));
        cv_text(40, 3, text_w(&FONT_B, info_of(set.bird)->en) <= (set.real ? 150 : 196) ? &FONT_B : &FONT_XS, info_of(set.bird)->en, C_CREAM);
        if (set.real) {
            cv_rect(196, 4, 40, 16, C_GOLD);
            cv_text(200, 5, &FONT_XS, "REAL", RGB(10, 16, 12));
        }
    }
    cv_rect(0, 23, 240, 1, C_GOLD);
    cv_blit(0, 0);
}

static void draw_photo(void)
{
    const photo_t *p = set.bird < NBIRD ? &PHOTOS[set.bird] : 0;
    const bird_info_t *b = info_of(set.bird);
    uint32_t x, y;
    cv_begin(240, 114, C_BG);
    if (set.bird == B_USER && !hidden) {   /* YOUR BIRD: no photo, a card */
        cv_rect(2, 1, 112, 112, C_PANEL);
        cv_text(20, 30, &FONT_M, "YOUR", C_GOLD);
        cv_text(20, 58, &FONT_M, "BIRD", C_GOLD);
        wrap(120, 4, 118, 15, 2, &FONT_S, b->en, C_GOLD);
        wrap(120, 38, 118, 13, 1, &FONT_XS, b->size, C_CREAM);
        wrap(120, 54, 118, 13, 4, &FONT_XS, SONG_USER.n ? "traced from your recording and sung by the FM-1" : "upload one from FM-1 Big Screen", C_LEAF);
    } else if (hidden) {                        /* the quiz: a silhouette of a question mark */
        cv_rect(2, 1, 112, 112, C_PANEL);
        cv_text(46, 40, &FONT_L, "?", C_GOLD);
        wrap(122, 10, 114, 15, 6, &FONT_S, "Listen. Press the key of the bird you hear. Three tries.", C_CREAM);
    } else {
        if (p && p->px)
            for (y = 0; y < PHOTO_W; y++)
                for (x = 0; x < PHOTO_W; x++) {
                    uint8_t v = p->px[(y * PHOTO_W + x) >> 1];
                    cv_pset(2 + (int32_t)x, 1 + (int32_t)y, p->pal[(x & 1u) ? (v & 15u) : (v >> 4)]);
                }
        {
            int32_t yy = 2;
            yy += 13 * wrap(120, yy, 118, 13, 2, &FONT_XS, b->es, C_GOLD);
            yy += 13 * wrap(120, yy, 118, 13, 2, &FONT_XS, b->sci, C_SOFT);
            cv_rect(120, yy + 2, 118, 16, status_ink(b->status));
            cv_text(124, yy + 4, &FONT_XS, STATUS_NAME[b->status], RGB(10, 16, 12));
            yy += 22;
            yy += 13 * wrap(120, yy, 118, 13, 1, &FONT_XS, b->size, C_CREAM);
            wrap(120, yy + 2, 118, 13, 3, &FONT_XS, b->rare, C_LEAF);
        }
    }
    cv_blit(0, 24);
}

static const char *const PAGE_NAME[NPAGE] = {"WHY IT IS HERE", "WHERE IT LIVES", "HABITAT", "HOW TO FIND IT", "HOW RARE",
                                             "DID YOU KNOW?", "DID YOU KNOW?", "DID YOU KNOW?", "ITS NAMES"};
static void draw_info(void)
{
    const bird_info_t *b = info_of(set.bird);
    const char *s;
    char t[8], n[4];
    cv_begin(240, 64, C_PANEL);
    if (hidden) {
        cv_text(6, 4, &FONT_XS, "THE QUIZ: GLO AGAIN TO STOP", C_SOFT);
        cv_blit(0, 138);
        return;
    }
    switch (set.page) {
    case 0: s = b->why; break;
    case 1: s = b->where; break;
    case 2: s = b->habitat; break;
    case 3: s = b->find; break;
    case 4: s = b->rare; break;
    case 5: s = b->fact[0]; break;
    case 6: s = b->fact[1][0] ? b->fact[1] : b->fact[0]; break;
    case 7: s = b->fact[2][0] ? b->fact[2] : b->fact[0]; break;
    default: s = b->es; break;
    }
    cv_text(6, 2, &FONT_XS, PAGE_NAME[set.page], C_GOLD);
    int_text((int32_t)set.page + 1, t);
    text_cat(t, "/");
    int_text((int32_t)NPAGE, n);
    text_cat(t, n);
    cv_text(234 - text_w(&FONT_XS, t), 2, &FONT_XS, t, C_SOFT);
    if (set.page == 8u) {
        wrap(6, 16, 228, 14, 1, &FONT_S, b->en, C_CREAM);
        wrap(6, 31, 228, 14, 1, &FONT_S, b->es, C_GOLD);
        wrap(6, 46, 228, 14, 1, &FONT_S, b->sci, C_SOFT);
    } else
        wrap(6, 16, 228, 15, 3, &FONT_S, s, C_CREAM);
    cv_blit(0, 138);
}

static void draw_foot(void)
{
    char t[40];
    int32_t w = real_where(), x;
    cv_begin(240, 38, C_BG);
    cv_rect(6, 3, 228, 6, C_PANEL);      /* the song: how far it is */
    if (w >= 0)
        cv_rect(6, 3, (int32_t)(228 * (w > 1000 ? 1000 : w) / 1000), 6, C_LEAF);
    t[0] = 0;
    text_cat(t, set.c.speed == 0 ? "x1" : set.c.speed == 1 ? "x1/2" : "x1/4");
    if (set.c.down) text_cat(t, set.c.down == 1 ? "  -1 OCT" : "  -2 OCT");
    text_cat(t, "  ");
    text_cat(t, PLACE_NAME[set.c.place]);
    if (set.c.loop) text_cat(t, "  LOOP");
    if (set.real) { t[0] = 0; text_cat(t, "SOUND: REAL, ON FM-1 BIG SCREEN"); }
    x = cv_text(6, 12, &FONT_XS, t, C_CREAM);
    if (sanct) {                         /* SANCTUARY, and who is singing now */
        x = cv_text(6, 25, &FONT_XS, "SANCTUARY", C_LEAF);
        t[0] = 0;
        if (sanct_now < NBIRD) {
            text_cat(t, "NOW: ");
            text_cat(t, INFO[sanct_now].en);
        } else
            text_cat(t, "...LISTEN");
        cv_text(x + 8, 25, text_w(&FONT_XS, t) <= 226 - x ? &FONT_XS : &FONT_T, t, C_CREAM);
    } else
        cv_text(6, 25, &FONT_XS, chorus ? "DAWN CHORUS ON (SEQ)" : quiz ? "QUIZ ON (GLO)" : set.real ? "SEL: BACK TO SYNTH" : "PLAY: SANCTUARY  SEQ: CHORUS  GLO: QUIZ", chorus || quiz || set.real ? C_GOLD : C_SOFT);
    cv_blit(0, 202);
}

static void draw_list(void)              /* the ranking: two columns, 1-14 and 15-27, the bird on show in gold */
{
    uint32_t half, r;
    for (half = 0; half < 2u; half++) {
        cv_begin(240, 108, C_BG);
        for (r = 0; r < 7u; r++) {
            uint32_t col;
            for (col = 0; col < 2u; col++) {
                uint32_t i = col * 14u + half * 7u + r;
                char t[40];
                if (i >= NBIRD)
                    continue;
                int_text((int32_t)i + 1, t);
                text_cat(t, " ");
                text_cat(t, INFO[i].en);
                cv_text(4 + (int32_t)col * 118, 2 + (int32_t)r * 15, text_w(&FONT_XS, t) <= 116 ? &FONT_XS : &FONT_T, t, i == set.bird ? C_GOLD : C_CREAM);
            }
        }
        cv_blit(0, 24 + (int32_t)half * 108);
    }
}

void app_ui_init(void)
{
    lcd_fill(0, 0, 240, 240, C_BG);
    ui.redraw = R_ALL;
    ui.seen_where = -2;
    info_t = plat_ms();
}

void app_frame(void)
{
    uint32_t now = plat_ms();
    int32_t w;
    input();
    chorus_tick(now);
    if (sanct)
        sanct_tick(now);
    if (quiz && !hidden && quiz_t && (int32_t)(now - quiz_t) >= 0)
        quiz_new();
    if (ann_on() && ann_where()) {
        char t[96];
        t[0] = 0;
        text_cat(t, "BIG SCREEN BIRDS OF THE WORLD. ");
        if (!hidden) {
            text_cat(t, info_of(set.bird)->en);
            if (set.bird < NBIRD) {
                text_cat(t, ". ");
                text_cat(t, STATUS_NAME[INFO[set.bird].status]);
            }
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until && ui.msg_shown) {
        ui.msg_shown = 0;
        ui.redraw |= R_HEAD;
    }
    if (now < ui.msg_until)
        ui.msg_shown = 1;
    if (!list_page && !hidden && now - info_t >= 9000u) {   /* the notes turn their own pages, slowly */
        set.page = (uint8_t)((set.page + 1u) % NPAGE);
        info_t = now;
        ui.redraw |= R_INFO;
    }
    w = real_where();
    if (w / 20 != ui.seen_where / 20 || (w < 0) != (ui.seen_where < 0)) {
        ui.seen_where = w;
        ui.redraw |= R_FOOT;
    }
    if (ui.redraw & R_HEAD)
        draw_head();
    if (list_page) {
        if (ui.redraw & (R_PHOTO | R_INFO))
            draw_list();
    } else {
        if (ui.redraw & R_PHOTO)
            draw_photo();
        if (ui.redraw & R_INFO)
            draw_info();
    }
    if ((ui.redraw & R_FOOT) && !list_page)
        draw_foot();
    ui.redraw = 0;
}

int app_file_busy(void) { return chorus || sanct; }
void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS) {
        settings_load();
        bird_set(&set.c);
    }
    ui.redraw = R_ALL;
}

int app_expect(const char *what, int *got)
{
    static const char *const N[] = {"bird", "page", "place", "voices", "chorus", "quiz", "speed", "sanctuary", "singing"};
    int v[9];
    uint32_t i;
    v[0] = set.bird; v[1] = set.page; v[2] = set.c.place; v[3] = (int)bird_voices();
    v[4] = chorus; v[5] = quiz; v[6] = set.c.speed; v[7] = sanct; v[8] = sanct_now == 0xFF ? -1 : sanct_now;
    for (i = 0; i < 9u; i++) {
        const char *a = N[i], *b = what;
        while (*a && *a == *b)
            a++, b++;
        if (!*a && !*b) {
            *got = v[i];
            return 1;
        }
    }
    return 0;
}
