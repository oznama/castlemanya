#include <stdlib.h>
#include <stdbool.h>

#include "utils.h"

RGBColor interpolateColor(RGBColor c1, RGBColor c2, uint16_t factor_q8) {
    RGBColor resultado;

    /* Aritmética entera en punto fijo Q8 optimizada para MIPS R3000A */
    int32_t diff_r = (int32_t)c2.r - (int32_t)c1.r;
    int32_t diff_g = (int32_t)c2.g - (int32_t)c1.g;
    int32_t diff_b = (int32_t)c2.b - (int32_t)c1.b;

    resultado.r = (unsigned char)((int32_t)c1.r + ((diff_r * (int32_t)factor_q8) >> 8));
    resultado.g = (unsigned char)((int32_t)c1.g + ((diff_g * (int32_t)factor_q8) >> 8));
    resultado.b = (unsigned char)((int32_t)c1.b + ((diff_b * (int32_t)factor_q8) >> 8));
    
    return resultado;
}

typedef struct {
    uint16_t value;
    uint16_t probability;
} MoneyDrop;

uint16_t drop_money(void)
{
    MoneyDrop moneys[3] = {
        {.value = 100, .probability = 20}, // 2%
        {.value = 50, .probability = 100}, // 10%
        {.value = 10, .probability = 400}  // 40%
    };

    uint16_t random_throw  = (rand() % 1000) + 1;
    for(uint8_t i=0; i<3; i++) {
        bool has_luck = random_throw  <= moneys[i].probability;
        if (has_luck) return moneys[i].value;
        random_throw -= moneys[i].probability;
    }

    return 0;
}

uint8_t drop_tea(void)
{
    return ((uint16_t)(rand() % 1000u) < 600u) ? 1u : 0u;
}