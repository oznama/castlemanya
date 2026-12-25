#pragma once

#include <stdint.h>
#include "enemy.h"

#define ZOMBIE_SPRITE_W 32
#define ZOMBIE_SPRITE_H 48

/* Estados del enemigo Zombie (fiel a Castlevania: Symphony of the Night) */
typedef enum
{
    ZOMBIE_STATE_EMERGING = 0, /* Emergiendo de la tierra (invulnerable / sin hitbox activo) */
    ZOMBIE_STATE_WALKING,      /* Marchando en linea recta hacia la posicion fijada */
    ZOMBIE_STATE_RESPAWN_WAIT  /* Esperando temporizador para reaparecer dinamicamente */
} ZombieState;

/* Carga la textura del zombie (ZOMBIE.TIM) en VRAM */
uint8_t zombie_init(void);

void zombie_invalidate_texture_cache(void);

/* Configura un enemigo con las propiedades iniciales del zombie */
void zombie_setup(Enemy *enemy, int32_t x, int32_t y);

/* Actualiza la lógica, movimiento, detección de obstáculos y reaparición del zombie */
void zombie_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h);

/* Renderiza el zombie aplicando la posición de cámara y orientación */
void zombie_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);

/* Aplica daño al zombie según las reglas de SotN (invulnerable mientras emerge) */
uint8_t zombie_take_damage(Enemy *enemy, uint16_t damage);
