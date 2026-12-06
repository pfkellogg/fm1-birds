/* SPDX-License-Identifier: MIT
 * BIG SCREEN BIRDS OF THE WORLD: each bird's facts (birdinfo.c, tools/make_info.py), in rank order. */
#pragma once
#include <stdint.h>
enum { ST_LC, ST_NT, ST_VU, ST_EN, ST_CR };   /* the IUCN Red List */
typedef struct {
    const char *en, *es, *sci, *size, *where, *habitat, *find, *why, *rare;
    const char *fact[3];
    uint8_t status;
} bird_info_t;
extern const bird_info_t INFO[27];
