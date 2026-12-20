#pragma once

#include <stdint.h>
#include <psxgpu.h>
#include "../engine/cd_loader.h"

#define SCREEN_XRES		320
#define SCREEN_YRES		240
#define GRAPHIC_FADE_STEPS 8
#define GRAPHIC_FADE_BLACK (GRAPHIC_FADE_STEPS + 1)
#define FLOOR_LIMIT 50

#define Z_ENEMY        12
#define Z_MANY          8
#define Z_ENEMY_WEAPON  4
#define Z_WHIP          3
#define Z_BG_COL       32
#define Z_BG_IMG       28
#define Z_TL_SOLID      6
#define Z_TL_TRANS     17
#define Z_DOOR         14
#define Z_MISC         16
#define Z_TL_DECOR      2

void graphic_init();
void graphic_display();
void graphic_fade_overlay(uint8_t level);
uint8_t graphic_fade_in_level(uint16_t frame, uint16_t duration);
uint8_t graphic_fade_out_level(uint16_t frame, uint16_t duration);

void render_rect(int x, int y, int w, int h, int r, int g, int b);
void render_rect_z(int x, int y, int w, int h, int r, int g, int b, uint32_t z);
void render_rect_additive_z(int x, int y, int w, int h, int r, int g, int b, uint32_t z);
void render_text(int x, int y, uint8_t z, const char *text);
void render_text_wave(int x, int y, uint8_t z, const char *text, uint8_t phase);
void render_sprt(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h, uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b);
void render_sprt_z(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h, uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b, uint32_t z);
void render_poly_ft4(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h, uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b, uint8_t rotateu, uint8_t rotatev);
void render_poly_ft4_z(CD_TEXTURE tim, int x, int y, uint32_t w, uint32_t h, uint8_t u, uint8_t v, uint8_t r, uint8_t g, uint8_t b, uint8_t rotateu, uint8_t rotatev, uint32_t z);