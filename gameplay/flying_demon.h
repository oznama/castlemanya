#pragma once

#include <stdint.h>
#include "enemy.h"

/* Estados del Demonio Volador (Flying / Earth Demon) */
typedef enum
{
    FLYING_DEMON_STATE_DORMANT = 0,
    FLYING_DEMON_STATE_HOVERING,       /* Vuelo a altura alcanzable */
    FLYING_DEMON_STATE_CHARGING,       /* Carga en el sprite 5 */
    FLYING_DEMON_STATE_ATTACKING,      /* Ataque con el sprite 6; esperando al proyectil */
    FLYING_DEMON_STATE_ATTACK_RECOVERY, /* Embestida melee hacia Many */
    FLYING_DEMON_STATE_RETURNING
} FlyingDemonState;

/* Carga la textura FLYDEM.TIM desde CD a VRAM */
uint8_t flying_demon_init(void);

void flying_demon_invalidate_texture_cache(void);

/* Configura un enemigo con las propiedades específicas del demonio volador */
void flying_demon_setup(Enemy *enemy, int32_t x, int32_t y);

/* Actualiza la IA, movimiento, timers y proyectiles del demonio volador */
void flying_demon_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h);

/* Obtiene la hitbox del frame visible actual en coordenadas de mundo */
void flying_demon_get_hitbox(
    const Enemy *enemy,
    int32_t *out_x,
    int32_t *out_y,
    int32_t *out_w,
    int32_t *out_h);

/* Renderiza el demonio volador y su proyectil activo en coordenadas de cámara */
void flying_demon_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);
