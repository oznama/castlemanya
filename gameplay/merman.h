#pragma once

#include <stdint.h>
#include "enemy.h"

#define MERMAN_SPRITE_W 32
#define MERMAN_SPRITE_H 48

typedef enum
{
    MERMAN_STATE_JUMPING = 0,
    MERMAN_STATE_LANDING,
    MERMAN_STATE_FADING,
    MERMAN_STATE_RESPAWN_WAIT
} MermanState;

uint8_t merman_init(void);
void merman_invalidate_texture_cache(void);
void merman_setup(Enemy *enemy, int32_t x, int32_t y);
void merman_update(
    Enemy *enemy,
    int32_t many_x,
    int32_t many_y,
    int32_t level_w,
    int32_t level_h);
void merman_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
uint8_t merman_take_damage(Enemy *enemy, uint16_t damage);
void merman_begin_respawn(Enemy *enemy);
uint8_t merman_is_contact_active(const Enemy *enemy);
