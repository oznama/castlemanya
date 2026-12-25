#pragma once

#include <stdint.h>
#include "enemy.h"

// Proyectiles
#define GROUND_ENEMY_FP_SHIFT 8
#define GROUND_ENEMY_WEAPON_W 16
#define GROUND_ENEMY_WEAPON_H 16

typedef enum
{
    GROUND_ENEMY_STATE_WALKING = 0,
    GROUND_ENEMY_STATE_ATTACKING,
} GroundEnemyState;

typedef enum
{
    GROUND_ENEMY_COMBAT_POSITIONING = 0,
    GROUND_ENEMY_COMBAT_WINDUP,
    GROUND_ENEMY_COMBAT_STRIKE
} GroundEnemyCombatState;

uint8_t ground_enemy_init(EnemyType type);
void ground_enemy_invalidate_texture_cache(void);
uint8_t ground_enemy_supports_type(EnemyType type);
void ground_enemy_setup(Enemy *enemy, EnemyType type, int32_t x, int32_t y);
void ground_enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y);
void ground_enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
uint8_t ground_enemy_is_attack_frame(const Enemy *enemy);
uint8_t ground_enemy_get_attached_weapon_hitbox(const Enemy *enemy, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h);