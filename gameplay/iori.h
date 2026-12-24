#pragma once

#include <stdint.h>
#include "enemy.h"

/* Estados específicos del jefe Iori Yagami */
typedef enum
{
    IORI_STATE_IDLE = 0,         /* Reposo inicial / Respiración con IORIBASE */
    IORI_STATE_THINKING,         /* En combate: quieto evaluando siguiente movimiento */
    IORI_STATE_RUN_FORWARD,      /* Corriendo hacia Many con IORIRUN */
    IORI_STATE_RUN_BACKWARD,     /* Corriendo alejándose de Many con IORIRUN */
    IORI_STATE_DODGE,            /* Esquiva ataques de Many con IORIDODGE */
    IORI_STATE_ATTACK_KICK,      /* Ataque melé: Patada (IORIATK sprites 1, 2, 3) */
    IORI_STATE_ATTACK_PUNCH,     /* Ataque melé: Puño (IORIATK sprites 4, 5, 6) */
    IORI_STATE_SPECIAL_TONYSHAK, /* Ataque a distancia: Tonyshak (IORIP1 sprites 1, 2, 3, 4) */
    IORI_STATE_SPECIAL_GUOF,     /* Ataque antiaéreo ascendente: Guof (IORIP2 sprites 1 a 6) */
    IORI_STATE_RECOVERY,         /* Timer de recuperación post-ataque */
    IORI_STATE_HURT,             /* Recibiendo daño (IORIATK sprites 7, 8) */
    IORI_STATE_WAIT_DIALOG,      /* Espera la conversación inicial */
    IORI_STATE_DEFEATED,         /* Derrotado: animación de caída con IORIDEF */
    IORI_STATE_WIN               /* Victoria: animación de victoria */
} IoriState;

/* Carga las texturas TIM de Iori desde el CD */
uint8_t iori_init(void);

void iori_invalidate_texture_cache(void);

/* Configura los datos de Iori en la estructura Enemy */
void iori_setup(Enemy *enemy, int32_t x, int32_t y);

/* Actualiza la lógica, movimiento e IA de Iori */
void iori_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h);

/* Renderiza los sprites de Iori y proyectil si está activo */
void iori_render(Enemy *enemy, int32_t cam_x, int32_t cam_y);

/* Aplica daño a Iori con retroceso e invulnerabilidad temporal */
uint8_t iori_take_damage(Enemy *enemy, uint16_t damage);

/* Retorna si Iori tiene un hitbox activo de ataque físico (patada, puño o guof) */
uint8_t iori_get_attack_hitbox(const Enemy *enemy, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h);

void iori_render_face(int32_t x, int32_t y);

void iori_start_death(Enemy *enemy);