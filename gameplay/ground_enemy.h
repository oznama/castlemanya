#pragma once

#include <stdint.h>
#include "enemy.h"

typedef enum
{
    GROUND_ENEMY_STATE_WALKING = 0,
    GROUND_ENEMY_STATE_ATTACKING,
    GROUND_ENEMY_STATE_RESTING
} GroundEnemyState;

void ground_enemy_init(void);
uint8_t ground_enemy_supports_type(EnemyType type);
void ground_enemy_setup(Enemy *enemy, EnemyType type, int32_t x, int32_t y);
void ground_enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y);
void ground_enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
uint8_t ground_enemy_is_attack_frame(const Enemy *enemy);