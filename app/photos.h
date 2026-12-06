/* SPDX-License-Identifier: MIT
 * BIG SCREEN BIRDS OF THE WORLD: the birds' pictures (photos.c, tools/build_photos.py). */
#pragma once
#include <stdint.h>
#define PHOTO_W 112u
typedef struct {
    const uint8_t *px;                   /* PHOTO_W x PHOTO_W, 4 bits a pixel (high nibble first) */
    uint16_t pal[16];                    /* RGB565 */
} photo_t;
extern const photo_t PHOTOS[27];
