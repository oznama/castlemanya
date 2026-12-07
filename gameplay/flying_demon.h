#pragma once

#include <stdint.h>
#include "enemy.h"

/* Estados del Demonio Volador (Flying / Earth Demon) */
typedef enum
{
    FLYING_DEMON_STATE_DORMANT = 0,
    FLYING_DEMON_STATE_HOVERING,       /* Vuelo a altura alcanzable */
    FLYING_DEMON_STATE_CHARGING,       /* Transición a frames de ataque y temblor en sprite 6 */
    FLYING_DEMON_STATE_ATTACKING,      /* Frame 7: dispara proyectil directo a Many */
    FLYING_DEMON_STATE_ATTACK_RECOVERY, /* Espera de impacto / cooldown tras el ataque */
    FLYING_DEMON_STATE_RETURNING
} FlyingDemonState;

/* Carga la textura EARTHDEM.TIM desde CD a VRAM */
uint8_t flying_demon_init(void);

/* Configura un enemigo con las propiedades específicas del demonio volador */
void flying_demon_setup(Enemy *enemy, int32_t x, int32_t y);

/* Actualiza la IA, movimiento, timers y proyectiles del demonio volador */
void flying_demon_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h);

/* Renderiza el demonio volador y su proyectil activo en coordenadas de cámara */
void flying_demon_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
