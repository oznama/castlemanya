#pragma once

#include <stdint.h>
#include "enemy.h"

typedef enum
{
    OZIEL_STATE_IDLE,
    OZIEL_STATE_TALK,
    OZIEL_STATE_INSTALL_KILL
} OzielState;

uint8_t oziel_init(void);
void oziel_invalidate_texture_cache(void);
void oziel_setup(Enemy *enemy, int32_t x, int32_t y);
void oziel_update(Enemy *enemy);
void oziel_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
uint8_t oziel_get_attack_hitbox(const Enemy *enemy, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h);
uint8_t oziel_take_damage(Enemy *enemy, uint16_t damage);
void oziel_render_face(int32_t x, int32_t y);