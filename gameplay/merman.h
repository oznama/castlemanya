#pragma once

#include <stdint.h>
#include "enemy.h"

#define MERMAN_SPRITE_W 32
#define MERMAN_SPRITE_H 48

uint8_t merman_init(void);
void merman_setup(Enemy *enemy, int32_t x, int32_t y);
void merman_update(
    Enemy *enemy,
    int32_t many_x,
    int32_t many_y,
    int32_t level_w,
    int32_t level_h);
void merman_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
