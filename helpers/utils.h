#pragma once

#include <stdint.h>

typedef struct {
    unsigned char r;
    unsigned char g;
    unsigned char b;
} RGBColor;

/* Interpolación lineal de color usando punto fijo Q8 (factor_q8 de 0 a 256, sin floats) */
RGBColor interpolateColor(RGBColor c1, RGBColor c2, uint16_t factor_q8);

uint16_t drop_money(void);
uint8_t drop_tea(void);