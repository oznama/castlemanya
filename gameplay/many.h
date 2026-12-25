#pragma once

#include "../graphics/animation.h"
#include "../engine/game_state.h"
#include "../engine/input.h"

#define MANY_COLLISION_WIDTH 16
#define MANY_COLLISION_HEIGHT 48
#define MANY_WHIP_HIT_EFFECT_SIZE 32
#define MANY_MAX_STRESS 100
#define MANY_TEA_STRESS_RELIEF 5

typedef enum
{
    MANY_STATE_IDLE,
    MANY_STATE_RUN,
    MANY_STATE_ATTACK,
    MANY_STATE_ATTACK_CROUNCH,
    MANY_STATE_JUMP,
    MANY_STATE_FALL,
    MANY_STATE_CROUNCH,
    MANY_STATE_HURT,
    MANY_STATE_BACKDASH,
    MANY_STATE_HIGHJUMP,
    MANY_STATE_DIED
} ManyState;

typedef struct
{
    uint8_t has_vampire_killer;
    uint8_t has_double_jump; // Si ya obtuvo el powerup
    uint8_t has_cross;
    uint8_t has_alucard_walk;
    uint8_t has_tarot_card;
    uint8_t has_high_jump; // Disponible si ya obtuvo dicha reliquia
} MANY_RELIQ;

typedef struct
{
    uint16_t max_hp, hp;
    uint8_t max_mp, mp, level;
    uint8_t max_stress, stress;
    int money, exp, att, def;
    uint32_t x, y;
    uint8_t direction;
    uint8_t grouded;
    uint8_t can_double_jump; // Disponible para usarse en el aire actual
    unsigned char r, g, b;
    ManyState current_state;
    MANY_RELIQ reliq;
    SPRITE_OBJECT anim[11];
} MANY_OBJECT;

void many_load_assets(void);
void many_render_whip_hit_effect(int32_t x, int32_t y, uint8_t frame);
void many_reset_new_game(void);
MANY_OBJECT* many_get_instance(void);
void many_set_position(int32_t world_x, int32_t world_y);
/* Coloca a Many en su posicion inicial y restablece el estado transitorio (usado por una partida nueva) */
void many_reset_spawn(void);
void many_render_in_camera(int32_t cam_x, int32_t cam_y);
void many_change_state(ManyState new_state);
void many_set_controls_locked(uint8_t locked);
void many_update_idle_animation(void);
void many_auto_walk_step(int8_t direction);
uint8_t many_load_face(void);
void many_render_face(int32_t x, int32_t y);

/* Actualiza y resuelve el movimiento y colisiones de Many en el nivel dinamico.
 * Devuelve GAME_STATE_GAMEOVER al terminar la secuencia de muerte y
 * GAME_STATE_GAME en cualquier otro caso. */
GameState many_update_in_level(
    uint16_t held_buttons,
    uint16_t pressed_buttons,
    const InputHistory *history,
    void *dynamic_level_ptr);

/* Otorga el efecto/habilidad de la reliquia recolectada */
void many_collect_relic(MANY_OBJECT *many_ptr, uint8_t relic_type);
/* Suma el valor del misc recolectado */
void many_collect_misc(MANY_OBJECT *many_ptr, uint8_t relic_type, uint8_t value);
void many_add_stress(MANY_OBJECT *many_ptr, uint8_t amount);

/* Retorna 1 si el látigo de Many está en un frame activo de ataque y calcula su hitbox en espacio de mundo */
uint8_t many_get_whip_hitbox(int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h);

/* Retorna 1 si Many puede recibir daño y calcula su hurtbox según su estado actual (de pie, agachado, etc.) */
uint8_t many_get_hurtbox(const MANY_OBJECT *many_ptr, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h);

/* Aplica daño a Many, activa la animación y retroceso de MANY_STATE_HURT e inmunidad temporal */
void many_take_damage(MANY_OBJECT *many_ptr, uint16_t damage, int32_t source_x);

void many_add_exp(MANY_OBJECT *many_ptr, uint16_t enemy_exp, uint8_t enemy_level);
int get_next_exp(uint8_t next_level);