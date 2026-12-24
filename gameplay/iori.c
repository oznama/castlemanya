#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>

#include "iori.h"
#include "many.h"
#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../helpers/collisions.h"
#include "../helpers/level/level_generator.h"
#include "../helpers/level/level_manager.h"

/*
 * Texturas cargadas de Iori:
 * 1. IORIBASE: 208x64, 4 sprites de 52x64 (respiración / pensar)
 * 2. IORIRUN:  160x224, 8 sprites de 80x56 en 4 filas x 2 columnas
 *              Los primeros 4 sprites (filas 1 y 2) corresponden a la animación de correr (IORIRUN)
 *              Los siguientes 4 sprites (filas 3 y 4) corresponden a la animación de esquivar (IORIDODGE)
 * 3. IORIATK:  192x240, 8 sprites de 64x80 en 3 filas:
 *              - Fila 0 (v=0):   sprites 1, 2, 3 (Patada)
 *              - Fila 1 (v=80):  sprites 4, 5, 6 (Puño)
 *              - Fila 2 (v=160): sprites 7, 8    (Daño)
 * 4. IORIP1:   192x72, 4 sprites de 48x72 en 1 fila (Tonyshak)
 * 5. IORIP2:   240x176, 6 sprites de 80x88 en 2 filas x 3 columnas (Guof)
 * 6. IORISFX:  240x240, 9 sprites de 80x80 en 3 3 filas x 3 columnas
 * 7. IORIDEF:  240x128, 5 sprites de 80x64 en 2 filas x 3 columnas (La ultima posicion de la fila 2 esta vacia)
 * 8. IORIWIN: 144x128, 8 sprites de 32x64 en 2 filas x 4 columnas
 */
static CD_TEXTURE s_tim_iori_base;
static CD_TEXTURE s_tim_iori_run;
static CD_TEXTURE s_tim_iori_attack;
static CD_TEXTURE s_tim_iori_p1;
static CD_TEXTURE s_tim_iori_p2;
static CD_TEXTURE s_tim_iori_sfx;
static CD_TEXTURE s_tim_iori_defeated;
static CD_TEXTURE s_tim_iori_win;
static CD_TEXTURE s_tim_iori_face;
static uint8_t s_iori_tims_loaded = 0;

/* Constantes de simulación y combate */
#define IORI_MAX_HP 120
#define IORI_DAMAGE_KICK 12
#define IORI_DAMAGE_PUNCH 10
#define IORI_DAMAGE_PROJECTILE 14
#define IORI_DAMAGE_GUOF 14
#define IORI_EXP 500

#define IORI_ACTIVATION_RANGE 180
#define IORI_MELEE_RANGE 16
#define IORI_PROJECTILE_MIN_RANGE 100
#define IORI_BACKOFF_DISTANCE 130

#define IORI_WALK_SPEED 2
#define IORI_RUN_SPEED 4
#define IORI_RETREAT_SPEED 3
#define IORI_DODGE_SPEED 5
#define IORI_KNOCKBACK_SPEED 2
#define IORI_DODGE_MIN_TRIGGER_HITS 1
#define IORI_DODGE_MAX_TRIGGER_HITS 3
#define IORI_GUOF_JUMP_CHANCE 40
#define IORI_WIN_RECOVERY_FRAMES 60

#define IORI_GRAVITY 1
#define IORI_MAX_FALL_SPEED 7

/* Dimensiones base de colisión/hitbox de Iori en reposo */
#define IORI_COL_OFFSET_X 16
#define IORI_COL_W 20
#define IORI_COL_H 60

/* Variables internas de estado de IA */
static uint8_t s_iori_in_combat = 0;
static uint16_t s_think_timer = 0;
static uint16_t s_recovery_timer = 0;
static int32_t s_retreat_start_x = 0;
static uint8_t s_next_move = 0; /* 0: Melee, 1: Retreat, 2: Tonyshak, 3: Think */
static uint8_t s_consecutive_hits = 0;
static uint8_t s_dodge_trigger_hits = IORI_DODGE_MIN_TRIGGER_HITS;
static int8_t s_dodge_direction = 0;
static int32_t s_dodge_start_x = 0;
static int32_t s_dodge_required_distance = 0;
static uint8_t s_dodge_animation_finished = 0;
static uint8_t s_many_was_jumping = 0;

/* Variables para el proyectil Tonyshak a ras de suelo */
#define IORI_FP_SHIFT 8
#define TONYSHAK_SPEED (5 << IORI_FP_SHIFT)
#define TONYSHAK_PROJECTILE_FRAME_COUNT 4
#define TONYSHAK_PROJECTILE_FRAME_DELAY 6
#define TONYSHAK_PROJECTILE_SIZE 48
#define TONYSHAK_PROJECTILE_HITBOX_H 16

static const uint8_t s_tonyshak_projectile_u[TONYSHAK_PROJECTILE_FRAME_COUNT] = {
    160, 0, 160, 0
};
static const uint8_t s_tonyshak_projectile_v[TONYSHAK_PROJECTILE_FRAME_COUNT] = {
    0, 80, 0, 80
};

#define IORI_MANY_STILL_FRAMES 30

static int32_t s_last_many_x;
static int32_t s_last_many_y;
static uint16_t s_many_still_frames;
static uint8_t s_many_position_initialized;
static uint8_t s_many_stationary_mode;
static uint8_t s_stationary_retreat_done;

/* LCG determinista rápido para PS1 */
static uint32_t s_iori_rand_seed = 98765;
static uint16_t iori_rand(void)
{
    s_iori_rand_seed = s_iori_rand_seed * 1103515245 + 12345;
    return (uint16_t)((s_iori_rand_seed >> 16) & 0x7FFF);
}

static uint8_t iori_get_dodge_trigger_hits(void)
{
    return (uint8_t)(IORI_DODGE_MIN_TRIGGER_HITS + (iori_rand() % (IORI_DODGE_MAX_TRIGGER_HITS - IORI_DODGE_MIN_TRIGGER_HITS + 1)));
}

/* Secuencia de muerte de Iori estilo The King of Fighters (IORIDEF.TIM: 5 sprites)
 * Cinemática 2D en punto fijo (Q8) con gravedad, rebote y fricción:
 *   1) El golpe final lanza a Iori hacia atrás y arriba (vx y vy negativa).
 *   2) Durante el primer vuelo (bounces == 0) se aplica cámara lenta
 *      actualizando la física cada IORI_DEATH_SLOWMO_DIV frames.
 *   3) Al tocar el suelo rebota con velocidad amortiguada (BOUNCE_DAMPING)
 *      y fricción horizontal (FRICTION_DAMP).
 *   4) Cada rebote reduce la altura; cuando vy es demasiado débil queda tendido.
 * Sprites por fase:
 *   - Subiendo (vy < 0): sprite 1
 *   - Cayendo (vy > 0, bounces == 0): sprite 2
 *   - Rebotes (bounces >= 1): sprite 4 (subiendo) / sprite 5 (bajando)
 *   - Reposo final: sprite 5
 */
typedef enum
{
    IORI_DEATH_LAUNCH = 0,      /* Vuelo inicial en cámara lenta (sprites 1 y 2) */
    IORI_DEATH_BOUNCE_UP,       /* Rebote ascendente (sprite 4) */
    IORI_DEATH_BOUNCE_DOWN,     /* Caída tras el rebote (sprite 5) */
    IORI_DEATH_FINAL            /* Reposo final en el suelo (sprite 5) */
} IoriDeathPhase;

/* Punto fijo Q8: 1 píxel = 256 unidades */
#define IORI_KO_FP_SHIFT 8
#define IORI_KO_TO_FP(x) ((x) << IORI_KO_FP_SHIFT)
#define IORI_KO_FROM_FP(x) ((x) >> IORI_KO_FP_SHIFT)

/* Convierte una velocidad Q8 a píxeles truncando hacia cero (evita que
 * valores negativos sub-píxel se redondeen a -1 px con el shift aritmético). */
static inline int32_t iori_ko_fp_to_px(int32_t value)
{
    return (value >= 0) ? (value >> IORI_KO_FP_SHIFT)
                        : -((-value) >> IORI_KO_FP_SHIFT);
}

#define IORI_DEATH_LAUNCH_VX 4                      /* Impulso horizontal inicial (px/frame) */
#define IORI_DEATH_LAUNCH_VY (-6)                   /* Impulso vertical inicial (px/frame) */
#define IORI_DEATH_GRAVITY_Q8 64                    /* Gravedad Q8 por paso de física (0.25 px/frame²) */
#define IORI_DEATH_MAX_FALL_VY (8 << IORI_KO_FP_SHIFT) /* Velocidad vertical máxima de caída */
#define IORI_DEATH_BOUNCE_DAMPING 140               /* Coef. de rebote (140/256 ≈ 55%) */
#define IORI_DEATH_FRICTION_DAMP 170                /* Fricción horizontal (170/256 ≈ 66%) */
#define IORI_DEATH_MIN_BOUNCE_VY (3 << IORI_KO_FP_SHIFT) /* Vy mínima para rebotar (2-3 rebotes KOF) */
#define IORI_DEATH_SLOWMO_DIV 2                     /* Cámara lenta en el primer vuelo (1 de cada 2 frames) */

/* Fases del estado de muerte guardadas en Enemy (campos libres durante la muerte):
 * death_state = IoriDeathPhase, respawn_timer = cantidad de subpasos de física
 * aplicados en el frame (el acumulador de cámara lenta se deriva de death_timer),
 * attack_cooldown_timer = número de rebotes realizados. Las velocidades en punto
 * fijo Q8 se guardan en velocity_x / velocity_y (int16_t). */

uint8_t iori_init(void)
{
    if (s_iori_tims_loaded)
        return 1;

    int r1 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIBASE.TIM", &s_tim_iori_base);
    int r2 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIRUN.TIM", &s_tim_iori_run);
    int r3 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIATK.TIM", &s_tim_iori_attack);
    int r4 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIP1.TIM", &s_tim_iori_p1);
    int r5 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIP2.TIM", &s_tim_iori_p2);
    int r6 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORISFX.TIM", &s_tim_iori_sfx);
    int r7 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIDEF.TIM", &s_tim_iori_defeated);
    int r8 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIWIN.TIM", &s_tim_iori_win);
    int r9 = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\IORI\\IORIFACE.TIM", &s_tim_iori_face);

    if (r1 == 0 && r2 == 0 && r3 == 0 && r4 == 0
        && r5 == 0 && r6 == 0 && r7 == 0 && r8 == 0 && r9 == 0)
    {
        s_iori_tims_loaded = 1;
        return 1;
    }

    printf("Error cargando texturas de Iori: %d, %d, %d, %d, %d, %d, %d, %d, %d\n",
           r1, r2, r3, r4, r5, r6, r7, r8, r9);
    return 0;
}

void iori_invalidate_texture_cache(void)
{
    s_iori_tims_loaded = 0;
}

void iori_setup(Enemy *enemy, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    enemy->type = ENEMY_IORI;
    enemy->weaponType = WEAPON_TYPE_ATTACHED;
    enemy->active = 1;
    enemy->state = IORI_STATE_WAIT_DIALOG;

    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->x = x;
    enemy->y = y;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->direction = 0; /* Por defecto mirando a la izquierda hacia Many */

    enemy->hp = IORI_MAX_HP;
    enemy->max_hp = IORI_MAX_HP;
    enemy->damage = IORI_DAMAGE_PUNCH;
    enemy->exp = IORI_EXP;
    enemy->level = 10;
    enemy->invulnerable_timer = 0;
    enemy->hit_this_attack = 0;
    enemy->respawn_timer = 0;
    enemy->attack_cooldown_timer = 0;
    enemy->category = ENEMY_CATEGORY_BOSS;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_BOSS;
    enemy->death_state = 0;

    enemy->col_w = IORI_COL_W;
    enemy->col_h = IORI_COL_H;
    enemy->weapon_offset = 0;

    /* Animación base de respiración */
    enemy->anim.w = 52;
    enemy->anim.h = 64;
    enemy->anim.u = 0;
    enemy->anim.v = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = 4;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = 10;
    enemy->anim.anim_dir = 1;

    if (enemy->state == IORI_STATE_WIN)
    {
        enemy->anim.w = 32;
        enemy->anim.h = 64;
        enemy->anim.total_frames = 8;
        enemy->anim.anim_speed = 16;
    }

    /* Proyectil Tonyshak inactivo */
    enemy->projectile_active = 0;
    enemy->projectile_x_fp = 0;
    enemy->projectile_y_fp = 0;
    enemy->projectile_vx_fp = 0;
    enemy->projectile_vy_fp = 0;
    enemy->projectile_u = 0;
    enemy->projectile_v = 0;

    s_iori_in_combat = 0;
    s_think_timer = 0;
    s_recovery_timer = 0;
    s_retreat_start_x = x;
    s_consecutive_hits = 0;
    s_dodge_trigger_hits = iori_get_dodge_trigger_hits();
    s_dodge_direction = 0;
    s_dodge_start_x = 0;
    s_dodge_required_distance = 0;
    s_dodge_animation_finished = 0;
    s_many_was_jumping = 0;

    s_many_position_initialized = 0;
    s_many_still_frames = 0;
    s_many_stationary_mode = 0;
    s_stationary_retreat_done = 0;
}

static uint8_t iori_update_animation_once(SPRITE_OBJECT *anim)
{
    if (!anim || anim->total_frames <= 1)
        return 1;

    if (anim->current_frame >= anim->total_frames - 1)
    {
        if (anim->anim_timer < anim->anim_speed)
            anim->anim_timer++;

        return anim->anim_timer >= anim->anim_speed;
    }

    anim->anim_timer++;
    if (anim->anim_timer < anim->anim_speed)
        return 0;

    anim->anim_timer = 0;
    anim->current_frame++;
    return 0;
}

static void iori_change_state(Enemy *enemy, IoriState new_state)
{
    if (enemy->state != (uint8_t)new_state)
    {
        switch (new_state)
        {
        case IORI_STATE_ATTACK_PUNCH:
            audio_play_sfx(AUIDO_SFX_IORI_H1, SPEED_1X);
            break;
        case IORI_STATE_ATTACK_KICK:
            audio_play_sfx(AUIDO_SFX_IORI_H2, SPEED_1X);
            break;
        case IORI_STATE_SPECIAL_TONYSHAK:
            audio_play_sfx(AUIDO_SFX_IORI_S1, SPEED_1X);
            break;
        case IORI_STATE_SPECIAL_GUOF:
            audio_play_sfx(AUIDO_SFX_IORI_S2, SPEED_1X);
            break;
        case IORI_STATE_HURT:
            audio_play_sfx(AUIDO_SFX_IORI_HURT, SPEED_1X);
            break;
        case IORI_STATE_DEFEATED:
            audio_play_sfx(AUIDO_SFX_IORI_DIE, SPEED_1X);
            break;
        case IORI_STATE_WIN:
            audio_play_sfx(AUIDO_SFX_IORI_WIN, SPEED_1X);
            break;
        default:
            break;
        }
    }

    enemy->state = (uint8_t)new_state;
    enemy->anim.current_frame = 0;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_dir = 1;

    switch (new_state)
    {
    case IORI_STATE_IDLE:
    case IORI_STATE_THINKING:
    case IORI_STATE_WAIT_DIALOG:
        enemy->anim.w = 52;
        enemy->anim.h = 64;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 4;
        enemy->anim.anim_speed = 10;
        enemy->velocity_x = 0;
        break;

    case IORI_STATE_RUN_FORWARD:
    case IORI_STATE_RUN_BACKWARD:
        enemy->anim.w = 80;
        enemy->anim.h = 56;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 4;
        enemy->anim.anim_speed = 6;
        break;

    case IORI_STATE_DODGE:
        s_dodge_animation_finished = 0;
        enemy->anim.w = 80;
        enemy->anim.h = 56;
        enemy->anim.u = 0;
        enemy->anim.v = 112;
        enemy->anim.total_frames = 4;
        enemy->anim.anim_speed = 3;
        enemy->velocity_x = (int16_t)(s_dodge_direction * IORI_DODGE_SPEED);
        enemy->damage = 0;
        break;

    case IORI_STATE_ATTACK_KICK:
        s_consecutive_hits = 0;
        enemy->anim.w = 64;
        enemy->anim.h = 80;
        enemy->anim.u = 0;
        enemy->anim.v = 0; /* Renglón 0 */
        enemy->anim.total_frames = 3;
        enemy->anim.anim_speed = 7;
        enemy->velocity_x = 0;
        enemy->damage = IORI_DAMAGE_KICK;
        break;

    case IORI_STATE_ATTACK_PUNCH:
        s_consecutive_hits = 0;
        enemy->anim.w = 64;
        enemy->anim.h = 80;
        enemy->anim.u = 0;
        enemy->anim.v = 80; /* Renglón 1 */
        enemy->anim.total_frames = 3;
        enemy->anim.anim_speed = 7;
        enemy->velocity_x = 0;
        enemy->damage = IORI_DAMAGE_PUNCH;
        break;

    case IORI_STATE_SPECIAL_TONYSHAK:
        s_consecutive_hits = 0;
        enemy->anim.w = 48;
        enemy->anim.h = 72;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 4;
        enemy->anim.anim_speed = 8;
        enemy->velocity_x = 0;
        enemy->damage = IORI_DAMAGE_PROJECTILE;
        enemy->weapon_fired = 0;
        break;

    case IORI_STATE_SPECIAL_GUOF:
        s_consecutive_hits = 0;
        enemy->anim.w = 80;
        enemy->anim.h = 88;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 6;
        enemy->anim.anim_speed = 3;
        enemy->velocity_x = enemy->direction ? 1 : -1;
        enemy->velocity_y = -12; /* Impulso hacia arriba inicial */
        enemy->damage = IORI_DAMAGE_GUOF;
        break;

    case IORI_STATE_RECOVERY:
        enemy->anim.w = 52;
        enemy->anim.h = 64;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 4;
        enemy->anim.anim_speed = 12;
        enemy->velocity_x = 0;
        break;

    case IORI_STATE_HURT:
        enemy->anim.w = 64;
        enemy->anim.h = 80;
        enemy->anim.u = 0;
        enemy->anim.v = 160; /* Renglón 2 */
        enemy->anim.total_frames = 2;
        enemy->anim.anim_speed = 10;
        enemy->velocity_x = enemy->direction ? -IORI_KNOCKBACK_SPEED : IORI_KNOCKBACK_SPEED;
        break;

    case IORI_STATE_DEFEATED:
        enemy->anim.w = 80;
        enemy->anim.h = 64;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 5;
        enemy->anim.anim_speed = 24;
        /* Impulso inicial KOF: hacia atrás y hacia arriba en punto fijo Q8.
         * direction == 1 mira a la derecha, por lo que el retroceso es hacia la izquierda. */
        enemy->velocity_x = (int16_t)(enemy->direction
            ? -IORI_KO_TO_FP(IORI_DEATH_LAUNCH_VX)
            : IORI_KO_TO_FP(IORI_DEATH_LAUNCH_VX));
        enemy->velocity_y = (int16_t)IORI_KO_TO_FP(IORI_DEATH_LAUNCH_VY);
        enemy->damage = 0;
        enemy->projectile_active = 0;
        break;

    case IORI_STATE_WIN:
        enemy->anim.w = 32;
        enemy->anim.h = 64;
        enemy->anim.u = 0;
        enemy->anim.v = 0;
        enemy->anim.total_frames = 8;
        enemy->anim.anim_speed = 16;
        enemy->velocity_x = 0;
        break;
    }
}

static void iori_decide_next_action(Enemy *enemy, int32_t dist_x)
{
    /*
     * En modo combate, puede decidir aleatoriamente:
     * 1. Correr hacia Many para atacar (patada o puño).
     * 2. Lanzar ataque especial Tonyshak si está a distancia suficiente.
     * 3. Correr en sentido contrario para alejarse considerablemente.
     * 4. Quedarse quieto unos segundos simulando que está pensando.
     */
    uint16_t roll = iori_rand() % 100;

    if (dist_x > IORI_PROJECTILE_MIN_RANGE && roll < 35)
    {
        /* Tonyshak a distancia */
        iori_change_state(enemy, IORI_STATE_SPECIAL_TONYSHAK);
    }
    else if (roll < 60)
    {
        /* Correr hacia Many para atacar cuerpo a cuerpo */
        iori_change_state(enemy, IORI_STATE_RUN_FORWARD);
    }
    else if (roll < 80)
    {
        /* Correr alejándose de Many */
        s_retreat_start_x = enemy->x;
        iori_change_state(enemy, IORI_STATE_RUN_BACKWARD);
    }
    else
    {
        /* Pensando / en guardia durante 8-15 frames */
        s_think_timer = 8 + (iori_rand() % 8);
        iori_change_state(enemy, IORI_STATE_THINKING);
    }
}

static uint8_t iori_has_retreat_space(const DynamicLevel *level, const Enemy *enemy, int32_t many_dx)
{
    if (!level || !enemy)
        return 0;

    int32_t retreat_dir = (many_dx >= 0) ? -1 : 1;

    for (int32_t distance = 8; distance < IORI_BACKOFF_DISTANCE; distance += 8)
    {
        int32_t check_x = enemy->x + retreat_dir * distance;

        if (level_check_box_collision(
                level, check_x, enemy->y, IORI_COL_W, IORI_COL_H))
            return 0;
    }

    int32_t retreat_x = enemy->x + retreat_dir * IORI_BACKOFF_DISTANCE;

    return !level_check_box_collision(
        level, retreat_x, enemy->y, IORI_COL_W, IORI_COL_H);
}

static void iori_start_stationary_pattern(Enemy *enemy, int32_t dx, const DynamicLevel *level)
{
    if (!s_stationary_retreat_done)
    {
        s_stationary_retreat_done = 1;

        if (iori_has_retreat_space(level, enemy, dx))
        {
            s_retreat_start_x = enemy->x;
            iori_change_state(enemy, IORI_STATE_RUN_BACKWARD);
            return;
        }
    }

    iori_change_state(enemy, IORI_STATE_SPECIAL_TONYSHAK);
}

static void iori_track_many_motion(int32_t many_x, int32_t many_y)
{
    if (!s_many_position_initialized)
    {
        s_last_many_x = many_x;
        s_last_many_y = many_y;
        s_many_position_initialized = 1;
        return;
    }

    if (many_x != s_last_many_x || many_y != s_last_many_y)
    {
        s_last_many_x = many_x;
        s_last_many_y = many_y;
        s_many_still_frames = 0;
        s_many_stationary_mode = 0;
        s_stationary_retreat_done = 0;
        return;
    }

    if (s_many_still_frames < IORI_MANY_STILL_FRAMES)
        s_many_still_frames++;

    if (s_many_still_frames >= IORI_MANY_STILL_FRAMES &&
        !s_many_stationary_mode)
    {
        s_many_stationary_mode = 1;
        s_stationary_retreat_done = 0;
    }
}

/* Actualiza la animación de muerte de Iori con física propia en punto fijo Q8:
 * impulso inicial, gravedad, parábola amplia, rebotes amortiguados y fricción
 * horizontal al golpear el suelo, con cámara lenta durante el primer vuelo. */
static void iori_update_defeated(Enemy *enemy, DynamicLevel *level)
{
    uint8_t phase = enemy->death_state;

    /* Fase final: reposo tendido sobre el sprite 5 */
    if (phase == IORI_DEATH_FINAL)
    {
        enemy->anim.current_frame = 4; /* Sprite 5 */
        enemy->velocity_x = 0;
        enemy->velocity_y = 0;
        enemy->death_timer = enemy->death_duration;
        return;
    }

    /* Cámara lenta: durante el primer vuelo (sin rebotes aún) solo se avanza
     * la física 1 de cada IORI_DEATH_SLOWMO_DIV frames. respawn_timer guarda
     * cuántos subpasos se aplicaron en este frame (0 o 1); el acumulador entre
     * frames se obtiene del resto de death_timer. */
    uint8_t physics_steps = 1;
    if (enemy->attack_cooldown_timer == 0)
    {
        if ((enemy->death_timer % IORI_DEATH_SLOWMO_DIV) != 0)
            physics_steps = 0;
    }
    enemy->respawn_timer = physics_steps;

    for (uint8_t step = 0; step < physics_steps; step++)
    {
        phase = enemy->death_state;
        if (phase == IORI_DEATH_FINAL)
            break;

        /* 1. Velocidades en punto fijo Q8.
         * Se leen siempre desde Enemy para conservar exactamente los 16 bits
         * guardados (vx/vy en Q8 caben en int16_t: ±127 px/frame). */
        int32_t vx = enemy->velocity_x;
        int32_t vy = enemy->velocity_y;

        /* 2. Gravedad (con límite de velocidad de caída) */
        vy += IORI_DEATH_GRAVITY_Q8;
        if (vy > IORI_DEATH_MAX_FALL_VY)
            vy = IORI_DEATH_MAX_FALL_VY;

        /* 3. Desplazamiento en píxeles: la velocidad Q8 se conserva íntegra
         * (incluida su fracción) y el residuo sub-píxel se trunca por frame. */
        int32_t px = iori_ko_fp_to_px(vx);
        int32_t py = iori_ko_fp_to_px(vy);

        int32_t x = enemy->x;
        int32_t y = enemy->y;
        int32_t move_vx = px;
        int32_t move_vy = py;
        bool grounded = false;

        if (level)
        {
            level_resolve_entity_collision(
                level, &x, &y, &move_vx, &move_vy,
                IORI_COL_W, IORI_COL_H,
                -1, &grounded);
        }
        else
        {
            x += px;
            y += py;
            grounded = (py > 0);
            if (grounded)
                move_vy = 0;
        }

        /* Si chocó contra una pared, se anula el movimiento horizontal.
         * Si chocó contra el techo (ascenso), se anula el movimiento vertical.
         * El impacto contra el suelo NO anula vy: lo usa el rebote de abajo. */
        if (move_vx != px)
            vx = 0;
        if (py < 0 && move_vy != py)
            vy = 0;

        enemy->x = x;
        enemy->y = y;

        /* 4. Colisión con el suelo: rebote amortiguado y fricción */
        if (grounded && vy > 0)
        {
            int32_t bounce_vy = -((vy * IORI_DEATH_BOUNCE_DAMPING) >> IORI_KO_FP_SHIFT);

            if (-bounce_vy > IORI_DEATH_MIN_BOUNCE_VY)
            {
                /* Rebote con energía suficiente: invertir vy amortiguado
                 * y reducir vx por roce con el suelo */
                vy = bounce_vy;
                vx = (vx * IORI_DEATH_FRICTION_DAMP) >> IORI_KO_FP_SHIFT;
                enemy->attack_cooldown_timer++;
                enemy->death_state = IORI_DEATH_BOUNCE_UP;
                enemy->anim.current_frame = 3; /* Sprite 4 rebotando */
            }
            else
            {
                /* Rebote demasiado débil: queda tendido en el suelo */
                vy = 0;
                vx = 0;
                enemy->death_state = IORI_DEATH_FINAL;
                enemy->anim.current_frame = 4; /* Sprite 5 tendido */
            }
        }
        else if (grounded && enemy->death_state != IORI_DEATH_BOUNCE_UP)
        {
            /* Contacto sobre el piso sin velocidad de caída (durante un rebote
             * ascendente ya se viene de un contacto, no debe detenerse) */
            vy = 0;
            vx = 0;
            enemy->death_state = IORI_DEATH_FINAL;
            enemy->anim.current_frame = 4; /* Sprite 5 tendido */
        }

        enemy->velocity_x = (int16_t)vx;
        enemy->velocity_y = (int16_t)vy;

        /* 5. Espectro de sprites según la fase y el sentido vertical */
        if (enemy->death_state == IORI_DEATH_LAUNCH)
        {
            /* Vuelo inicial: sprite 1 subiendo, sprite 2 cayendo */
            enemy->anim.current_frame = (vy < 0) ? 0 : 1;
        }
        else if (enemy->death_state == IORI_DEATH_BOUNCE_UP && vy >= 0)
        {
            /* Punto más alto del rebote: inicia la caída con sprite 5 */
            enemy->death_state = IORI_DEATH_BOUNCE_DOWN;
            enemy->anim.current_frame = 4; /* Sprite 5 */
        }
    }

    /* La física finaliza cuando Iori queda tendido: death_duration funciona
     * como limite de seguridad, no como una espera fija tras la animación. */
    if (enemy->death_state == IORI_DEATH_FINAL)
        enemy->death_timer = enemy->death_duration;
}

void iori_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h)
{
    if (!enemy || !enemy->active)
        return;

    DynamicLevel *level = level_manager_get_current_level();

    /* Mientras está derrotado, ejecutar solo la secuencia de muerte/rebotes */
    if (enemy->state == IORI_STATE_DEFEATED)
    {
        iori_update_defeated(enemy, level);
        return;
    }

    MANY_OBJECT *many = many_get_instance();
    int32_t dx = many_x - enemy->x;
    int32_t dist_x = dx < 0 ? -dx : dx;
    uint8_t many_is_jumping = many->current_state == MANY_STATE_JUMP || many->current_state == MANY_STATE_HIGHJUMP;
    uint8_t many_jump_started = many_is_jumping && !s_many_was_jumping;
    s_many_was_jumping = many_is_jumping;

    if (many->hp == 0)
    {
        if (enemy->state != IORI_STATE_WIN &&
            enemy->state != IORI_STATE_RECOVERY)
        {
            s_recovery_timer = IORI_WIN_RECOVERY_FRAMES;
            iori_change_state(enemy, IORI_STATE_RECOVERY);
        }

        if (enemy->state == IORI_STATE_RECOVERY)
        {
            enemy->velocity_x = 0;
            update_animation(&enemy->anim);

            if (s_recovery_timer > 0)
                s_recovery_timer--;
        }
        else
        {
            update_animation(&enemy->anim);
        }

        goto apply_physics;
    }

    iori_track_many_motion(many_x, many_y);

    /* Actualizar proyectil Tonyshak si está activo */
    if (enemy->projectile_active)
    {
        enemy->projectile_x_fp += enemy->projectile_vx_fp;
        enemy->projectile_y_fp += enemy->projectile_vy_fp;

        int32_t proj_x = enemy->projectile_x_fp >> IORI_FP_SHIFT;

        if (proj_x < 0 || proj_x > level_w)
        {
            enemy->projectile_active = 0;
        }
        else
        {
            enemy->projectile_v++;

            if (enemy->projectile_v >= TONYSHAK_PROJECTILE_FRAME_DELAY)
            {
                enemy->projectile_v = 0;
                enemy->projectile_u++;

                if (enemy->projectile_u >= TONYSHAK_PROJECTILE_FRAME_COUNT)
                    enemy->projectile_u = 0;
            }
        }
    }

    /* 1. Comportamiento según el estado */
    switch ((IoriState)enemy->state)
    {
    case IORI_STATE_WIN:
        update_animation(&enemy->anim);
        break;

    case IORI_STATE_WAIT_DIALOG:
        enemy->direction = (dx >= 0) ? 1 : 0;
        update_animation(&enemy->anim);
        break;
    case IORI_STATE_IDLE:
    {
        /* Orientación hacia Many */
        enemy->direction = (dx >= 0) ? 1 : 0;
        update_animation(&enemy->anim);

        /* Activar combate definitivo si Many entra en su rango */
        if (dist_x <= IORI_ACTIVATION_RANGE)
        {
            s_iori_in_combat = 1;

            if (s_many_stationary_mode)
                iori_start_stationary_pattern(enemy, dx, level);
            else
                iori_decide_next_action(enemy, dist_x);
        }
        break;
    }

    case IORI_STATE_THINKING:
    {
        enemy->direction = (dx >= 0) ? 1 : 0;
        update_animation(&enemy->anim);

        /* Comprobar si Many salta hacia Iori: Antiaéreo Guof prioritario */
        if (many_jump_started && (dist_x < 110) && (iori_rand() % 100) < IORI_GUOF_JUMP_CHANCE)
        {
            iori_change_state(enemy, IORI_STATE_SPECIAL_GUOF);
            break;
        }

        if (s_many_stationary_mode)
        {
            iori_start_stationary_pattern(enemy, dx, level);
        }
        else if (s_think_timer > 0)
        {
            s_think_timer--;
        }
        else
        {
            iori_decide_next_action(enemy, dist_x);
        }
        break;
    }

    case IORI_STATE_RUN_FORWARD:
    {
        enemy->direction = (dx >= 0) ? 1 : 0;
        enemy->velocity_x = enemy->direction ? IORI_RUN_SPEED : -IORI_RUN_SPEED;
        update_animation(&enemy->anim);

        /* Comprobar reacción antiaérea si Many salta hacia él */
        if (many_jump_started && (dist_x < 110) &&
            (iori_rand() % 100) < IORI_GUOF_JUMP_CHANCE)
        {
            iori_change_state(enemy, IORI_STATE_SPECIAL_GUOF);
            break;
        }

        /* Si llega a distancia melé, ejecutar ataque aleatorio (patada o puño) */
        if (dist_x <= IORI_MELEE_RANGE)
        {
            if (iori_rand() & 1)
            {
                iori_change_state(enemy, IORI_STATE_ATTACK_KICK);
            }
            else
            {
                iori_change_state(enemy, IORI_STATE_ATTACK_PUNCH);
            }
        }
        break;
    }

    case IORI_STATE_RUN_BACKWARD:
    {
        /* Corre en sentido contrario para alejarse de Many */
        uint8_t move_dir = (dx >= 0) ? 0 : 1; /* Al revés de donde está Many */
        enemy->direction = move_dir;
        enemy->velocity_x = move_dir ? IORI_RETREAT_SPEED : -IORI_RETREAT_SPEED;
        update_animation(&enemy->anim);

        int32_t moved_dist = enemy->x - s_retreat_start_x;
        if (moved_dist < 0)
            moved_dist = -moved_dist;

        /* Si se topa con una pared o límite del nivel (vx == 0) o ya recorrió la distancia */
        uint8_t hit_boundary = (enemy->velocity_x == 0 && (enemy->x <= 16 || enemy->x >= level_w - IORI_COL_W - 16));

        if (moved_dist >= IORI_BACKOFF_DISTANCE || dist_x >= 220 || hit_boundary)
        {
            /* Fin de la retirada, evaluar siguiente acción */
            s_think_timer = 8 + (iori_rand() % 8);
            iori_change_state(enemy, IORI_STATE_THINKING);
        }
        break;
    }

    case IORI_STATE_DODGE:
        enemy->direction = (s_dodge_direction > 0);
        enemy->velocity_x = (int16_t)(s_dodge_direction * IORI_DODGE_SPEED);
        if (iori_update_animation_once(&enemy->anim))
            s_dodge_animation_finished = 1;
        break;

    case IORI_STATE_ATTACK_KICK:
    case IORI_STATE_ATTACK_PUNCH:
    {
        enemy->velocity_x = 0;
        uint8_t finished = iori_update_animation_once(&enemy->anim);
        if (finished)
        {
            /* Después de cada ataque, timer de recuperación y luego retroceder */
            s_recovery_timer = 6;
            iori_change_state(enemy, IORI_STATE_RECOVERY);
        }
        break;
    }

    case IORI_STATE_SPECIAL_TONYSHAK:
    {
        enemy->velocity_x = 0;
        /* Lanzar proyectil en frame 3 */
        uint8_t finished = iori_update_animation_once(&enemy->anim);
        if (enemy->anim.current_frame >= 3 && !enemy->weapon_fired)
        {
            enemy->projectile_active = 1;
            enemy->projectile_u = 0;
            enemy->projectile_v = 0;

            int32_t proj_spawn_x = enemy->direction
                ? enemy->x + 40
                : enemy->x - 16;

            enemy->projectile_x_fp = proj_spawn_x << IORI_FP_SHIFT;
            enemy->projectile_y_fp = (enemy->y + 44) << IORI_FP_SHIFT;
            enemy->projectile_vx_fp = enemy->direction
                ? TONYSHAK_SPEED
                : -TONYSHAK_SPEED;
            enemy->projectile_vy_fp = 0;
            enemy->weapon_fired = 1;
        }

        if (finished)
        {
            s_recovery_timer = 20;
            iori_change_state(enemy, IORI_STATE_RECOVERY);
        }
        break;
    }

    case IORI_STATE_SPECIAL_GUOF:
    {
        /*
         * Ataque antiaéreo Guof:
         * Sprites 0 a 3 (sprites 1 a 4 del tim): fase ascendente elevándose por el aire.
         * Sprites 4 y 5 (sprites 5 y 6 del tim): fase descendente y caída hacia el suelo.
         */
        enemy->anim.anim_speed = (enemy->anim.current_frame >= 4) ? 12 : 3;
        iori_update_animation_once(&enemy->anim);
        break;
    }

    case IORI_STATE_RECOVERY:
    {
        enemy->velocity_x = 0;
        update_animation(&enemy->anim);
        if (s_recovery_timer > 0)
        {
            s_recovery_timer--;
        }
        else
        {
            if (s_many_stationary_mode)
            {
                s_stationary_retreat_done = 1;

                if (iori_has_retreat_space(level, enemy, dx))
                {
                    s_retreat_start_x = enemy->x;
                    iori_change_state(enemy, IORI_STATE_RUN_BACKWARD);
                }
                else
                {
                    iori_change_state(enemy, IORI_STATE_SPECIAL_TONYSHAK);
                }
            }
            else if (iori_has_retreat_space(level, enemy, dx))
            {
                s_retreat_start_x = enemy->x;
                iori_change_state(enemy, IORI_STATE_RUN_BACKWARD);
            }
            else
            {
                iori_change_state(enemy, IORI_STATE_RUN_FORWARD);
            }
        }
        break;
    }

    case IORI_STATE_HURT:
    {
        uint8_t finished = iori_update_animation_once(&enemy->anim);
        if (finished)
        {
            /* Recuperado del golpe, entra en retirada */
            s_retreat_start_x = enemy->x;
            iori_change_state(enemy, IORI_STATE_RUN_BACKWARD);
        }
        break;
    }

    case IORI_STATE_DEFEATED:
        /* Gestionado por iori_update_defeated antes de este switch */
        break;
    }

apply_physics:
    /* 2. Físicas y colisión con el escenario */
    if (enemy->velocity_y < IORI_MAX_FALL_SPEED) enemy->velocity_y += IORI_GRAVITY;

    int32_t x = enemy->x;
    int32_t y = enemy->y;
    int32_t vx = enemy->velocity_x;
    int32_t vy = enemy->velocity_y;
    bool grounded = false;
    int32_t requested_vx = vx;
    if (level)
    {
        level_resolve_entity_collision(
            level, &x, &y, &vx, &vy,
            IORI_COL_W, IORI_COL_H,
            -1, &grounded);
    }
    else
    {
        x += vx;
        y += vy;
    }

    enemy->x = x;
    enemy->y = y;
    enemy->velocity_x = (int16_t)vx;
    enemy->velocity_y = (int16_t)vy;

    if (many->hp == 0 &&
        enemy->state == IORI_STATE_RECOVERY &&
        s_recovery_timer == 0 &&
        grounded)
    {
        iori_change_state(enemy, IORI_STATE_WIN);
        return;
    }

    if (enemy->state == IORI_STATE_DODGE)
    {
        int32_t dodge_distance = enemy->x - s_dodge_start_x;
        if (dodge_distance < 0)
            dodge_distance = -dodge_distance;

        if (dodge_distance >= s_dodge_required_distance &&
            s_dodge_animation_finished)
        {
            s_recovery_timer = 6;
            iori_change_state(enemy, IORI_STATE_RECOVERY);
        }
    }

    /* Si Iori intentaba avanzar o retirarse pero chocó contra una pared (vx bloqueado a 0) */
    if (requested_vx != 0 && vx == 0)
    {
        if (enemy->state == IORI_STATE_RUN_BACKWARD)
        {
            enemy->direction = (dx >= 0) ? 1 : 0;
            iori_change_state(enemy, IORI_STATE_RUN_FORWARD);
        }
        else if (enemy->state == IORI_STATE_DODGE)
        {
            s_recovery_timer = 6;
            iori_change_state(enemy, IORI_STATE_RECOVERY);
        }
        else if (enemy->state == IORI_STATE_RUN_FORWARD && dist_x <= IORI_MELEE_RANGE + 24)
        {
            if (iori_rand() & 1)
                iori_change_state(enemy, IORI_STATE_ATTACK_KICK);
            else
                iori_change_state(enemy, IORI_STATE_ATTACK_PUNCH);
        }
    }

    /* Si estaba en Guof y tocó el suelo en los frames finales */
    if (enemy->state == IORI_STATE_SPECIAL_GUOF && grounded && enemy->anim.current_frame >= enemy->anim.total_frames - 1)
    {
        s_recovery_timer = 20;
        iori_change_state(enemy, IORI_STATE_RECOVERY);
    }
}

void iori_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active || !s_iori_tims_loaded)
        return;

    /* Parpadeo cuando está invulnerable */
    if (enemy->state != IORI_STATE_DEFEATED && enemy->invulnerable_timer > 0 && (enemy->invulnerable_timer & 2))
        return;

    uint8_t flip_u = (enemy->direction == 0) ? 1 : 0;
    int32_t draw_x = enemy->x - cam_x;
    int32_t draw_y = enemy->y - cam_y;

    CD_TEXTURE *cur_tim = &s_tim_iori_base;
    uint8_t u = 0, v = 0;
    uint32_t w = enemy->anim.w;
    uint32_t h = enemy->anim.h;

    switch ((IoriState)enemy->state)
    {
    case IORI_STATE_IDLE:
    case IORI_STATE_THINKING:
    case IORI_STATE_WAIT_DIALOG:
    case IORI_STATE_RECOVERY:
        cur_tim = &s_tim_iori_base;
        w = 52;
        h = 64;
        u = (uint8_t)(enemy->anim.current_frame * w);
        v = 0;
        /*
         * Centrado con respecto a la caja de colisión recortada:
         * El sprite base de respiración tiene 52 px de ancho.
         * La colisión mide 20 px con 16 px de margen a cada lado (16 + 20 + 16 = 52).
         * Por lo tanto, el origen del sprite se alinea con enemy->x - 16.
         */
        draw_x -= IORI_COL_OFFSET_X;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_RUN_FORWARD:
    case IORI_STATE_RUN_BACKWARD:
        cur_tim = &s_tim_iori_run;
        w = 80;
        h = 56;
        /* Cuadrícula 2x2: frames 0, 1 en fila 0; frames 2, 3 en fila 1 */
        u = (uint8_t)((enemy->anim.current_frame % 2) * w);
        v = (uint8_t)((enemy->anim.current_frame / 2) * h);
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_DODGE:
        cur_tim = &s_tim_iori_run;
        w = 80;
        h = 56;
        u = (uint8_t)((enemy->anim.current_frame % 2) * w);
        v = (uint8_t)(112 + ((enemy->anim.current_frame / 2) * h));
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_ATTACK_KICK:
        cur_tim = &s_tim_iori_attack;
        w = 64;
        h = 80;
        u = (uint8_t)(enemy->anim.current_frame * w);
        v = 0; /* Renglón 0 */
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_ATTACK_PUNCH:
        cur_tim = &s_tim_iori_attack;
        w = 64;
        h = 80;
        u = (uint8_t)(enemy->anim.current_frame * w);
        v = h; /* Renglón 1 */
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_SPECIAL_TONYSHAK:
        cur_tim = &s_tim_iori_p1;
        w = 48;
        h = 72;
        u = (uint8_t)(enemy->anim.current_frame * w);
        v = 0;
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);

        if (enemy->anim.current_frame >= 1 && enemy->anim.current_frame <= 2) {
            render_poly_ft4_z(
                s_tim_iori_sfx,
                draw_x, draw_y,
                w, w,
                enemy->anim.current_frame == 2 ? 80 : 0, 0,
                128, 128, 128,
                flip_u, 0, Z_ENEMY_WEAPON);
        }

        break;

    case IORI_STATE_SPECIAL_GUOF:
        cur_tim = &s_tim_iori_p2;
        w = 80;
        h = 88;
        /* Cuadrícula 2 filas x 3 columnas */
        u = (uint8_t)((enemy->anim.current_frame % 3) * w);
        v = (uint8_t)((enemy->anim.current_frame / 3) * h);
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);

        if (enemy->anim.current_frame >= 2 && enemy->anim.current_frame <= 4) {
            render_poly_ft4_z(
                s_tim_iori_sfx,
                draw_x, draw_y,
                w, w,
                enemy->anim.current_frame == 4 ? 160 : enemy->anim.current_frame == 3 ? w : 0, (w*2),
                128, 128, 128,
                flip_u, 0, Z_ENEMY_WEAPON);
        }

        break;

    case IORI_STATE_HURT:
        cur_tim = &s_tim_iori_attack;
        w = 64;
        h = 80;
        u = (uint8_t)(enemy->anim.current_frame * w);
        v = 160; /* Renglón 2 */
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_DEFEATED:
        cur_tim = &s_tim_iori_defeated;
        w = 80;
        h = 64;
        {
            /* El fotograma (0..4 = sprites 1..5) lo controla iori_update_defeated */
            uint8_t def_frame = enemy->anim.current_frame;
            uint8_t page_v = (uint8_t)(s_tim_iori_defeated.image_y & 0xFF);

            if (def_frame > 4)
                def_frame = 4;

            u = (uint8_t)((def_frame % 3) * w);
            v = (uint8_t)(page_v + (def_frame / 3) * h);
        }
        draw_x -= (20 - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;

    case IORI_STATE_WIN:
        cur_tim = &s_tim_iori_win;
        w = 36;
        h = 64;
        /* Cuadrícula 2 filas x 4 columnas */
        u = (uint8_t)((enemy->anim.current_frame % 4) * w);
        v = (uint8_t)((s_tim_iori_win.image_y & 0xFF) +
            (enemy->anim.current_frame / 4) * h);
        draw_x -= (w - IORI_COL_W) / 2;
        draw_y -= (h - IORI_COL_H);
        break;
    }

    render_poly_ft4_z(
        *cur_tim,
        draw_x, draw_y,
        w, h,
        u, v,
        128, 128, 128,
        flip_u, 0, Z_ENEMY);

    /* Renderizar proyectil púrpura a ras de suelo si está activo */
    if (enemy->projectile_active)
    {
        int32_t proj_scr_x = (enemy->projectile_x_fp >> IORI_FP_SHIFT) - cam_x;
        int32_t proj_scr_y = (enemy->projectile_y_fp >> IORI_FP_SHIFT) - cam_y - (TONYSHAK_PROJECTILE_SIZE - TONYSHAK_PROJECTILE_HITBOX_H);

        /* Ráfaga de energía púrpura (KOF Yagami flame): núcleo púrpura brillante */
        uint8_t frame = (uint8_t)enemy->projectile_u;
        render_poly_ft4_z(
            s_tim_iori_sfx,
            proj_scr_x, proj_scr_y,
            TONYSHAK_PROJECTILE_SIZE, TONYSHAK_PROJECTILE_SIZE,
            s_tonyshak_projectile_u[frame],
            s_tonyshak_projectile_v[frame],
            128, 128, 128,
            flip_u, 0, Z_ENEMY_WEAPON);
        }
}

void iori_render_face(int32_t x, int32_t y)
{
    if (!s_iori_tims_loaded) return;
    render_sprt_z(s_tim_iori_face, x, y, 64, 64, 0, 128, 128, 128, 128, 0);
}

uint8_t iori_take_damage(Enemy *enemy, uint16_t damage)
{
    if (!enemy || !enemy->active || enemy->is_dying || enemy->state == IORI_STATE_DEFEATED)
        return 0;

    if (enemy->state == IORI_STATE_DODGE)
        return 0;

    if (enemy->invulnerable_timer > 0)
        return 0;

    enemy->hp -= (int16_t)damage;
    enemy->invulnerable_timer = 64; /* I-frames mientras se recupera */

    if (enemy->hp <= 0)
    {
        enemy->hp = 0;
        enemy_begin_death(enemy);
        return 1; /* Derrotado */
    }

    s_consecutive_hits++;
    if (s_consecutive_hits >= s_dodge_trigger_hits)
    {
        MANY_OBJECT *many = many_get_instance();
        int32_t many_x = (int32_t)many->x;
        int32_t crossing_x;
        s_consecutive_hits = 0;
        s_dodge_trigger_hits = iori_get_dodge_trigger_hits();
        s_dodge_direction = (many_x >= enemy->x) ? 1 : -1;
        s_dodge_start_x = enemy->x;
        crossing_x = s_dodge_direction > 0
            ? many_x + MANY_COLLISION_WIDTH
            : many_x - IORI_COL_W;
        s_dodge_required_distance = crossing_x - s_dodge_start_x;
        if (s_dodge_required_distance < 0)
            s_dodge_required_distance = -s_dodge_required_distance;
        if (s_dodge_required_distance < IORI_COL_W)
            s_dodge_required_distance = IORI_COL_W;
        s_dodge_required_distance += IORI_MELEE_RANGE;
        enemy->direction = (s_dodge_direction > 0);
        iori_change_state(enemy, IORI_STATE_DODGE);
        return 0;
    }

    /* Mostrar animación de daño con retroceso */
    iori_change_state(enemy, IORI_STATE_HURT);
    return 0;
}

uint8_t iori_get_attack_hitbox(const Enemy *enemy, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h)
{
    if (!enemy || !enemy->active || enemy->is_dying || enemy->state == IORI_STATE_DEFEATED)
        return 0;

    switch ((IoriState)enemy->state)
    {
    case IORI_STATE_ATTACK_KICK:
        /* Patada activa en frames 1 y 2 */
        if (enemy->anim.current_frame >= 1)
        {
            *out_w = 32;
            *out_h = 24;
            *out_x = enemy->direction ? (enemy->x + IORI_COL_W) : (enemy->x - 32);
            *out_y = enemy->y + 20;
            return 1;
        }
        break;

    case IORI_STATE_ATTACK_PUNCH:
        /* Puño activo en frames 1 y 2 */
        if (enemy->anim.current_frame >= 1)
        {
            *out_w = 30;
            *out_h = 22;
            *out_x = enemy->direction ? (enemy->x + IORI_COL_W) : (enemy->x - 30);
            *out_y = enemy->y + 16;
            return 1;
        }
        break;

    case IORI_STATE_SPECIAL_GUOF:
        /* Antiaéreo Guof activo durante todo el ascenso (frames 0 a 3) */
        if (enemy->anim.current_frame <= 3)
        {
            *out_w = 36;
            *out_h = 50;
            *out_x = enemy->direction ? (enemy->x + 10) : (enemy->x - 10);
            *out_y = enemy->y - 10;
            return 1;
        }
        break;

    default:
        break;
    }

    return 0;
}

void iori_start_death(Enemy *enemy)
{
    if (!enemy)
        return;

    /* Reiniciar la secuencia de muerte: vuelo inicial KOF desde la posición actual */
    enemy->death_state = IORI_DEATH_LAUNCH;
    enemy->respawn_timer = 0;
    enemy->attack_cooldown_timer = 0;

    iori_change_state(enemy, IORI_STATE_DEFEATED);
    enemy->anim.current_frame = 0; /* Sprite 1 subiendo */
}