#include "flying_demon.h"
#include <stdio.h>
#include <stdlib.h>
#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../graphics/animation.h"

#define FLYING_DEMON_SPRITE_W 64
#define FLYING_DEMON_SPRITE_H 64
#define FLYING_DEMON_SPRITE_MAX_W 80
#define FLYING_DEMON_COL_W 59
#define FLYING_DEMON_COL_H 47

#define FLYING_DEMON_PROJECTILE_SIZE 32
#define FLYING_DEMON_FP_SHIFT 8

/* Temporizadores (en frames, 60fps) */
#define FLYING_DEMON_HOVER_TIME 180       /* ~3 segundos volando antes de atacar */
#define FLYING_DEMON_CHARGE_SHAKE_TIME 90 /* ~1.5 segundos temblando en sprite 5 */

/* Velocidades */
#define FLYING_DEMON_PROJECTILE_SPEED 3 /* Píxeles por frame */

/* Trayectoria suave del ataque melee (embestida y retorno): interpolación
 * con easing y arco vertical en lugar de movimiento rectilíneo a velocidad fija */
#define FLYING_DEMON_LUNGE_FRAMES 36
#define FLYING_DEMON_RETURN_FRAMES 48
#define FLYING_DEMON_LUNGE_ARC_HEIGHT 14 /* Píxeles de arco máximo en la embestida */
#define FLYING_DEMON_RETURN_ARC_HEIGHT 6  /* Píxeles de arco máximo en el retorno */

/* Radio de activación cuando Many llega a las coordenadas */
#define FLYING_DEMON_TRIGGER_DIST_X 200
#define FLYING_DEMON_TRIGGER_DIST_Y 140

static CD_TEXTURE s_demon_tim;
static uint8_t s_demon_tim_loaded = 0;
static uint32_t s_demon_rand_seed = 0x6d2b79f5u;

typedef struct
{
    uint8_t u;
    uint8_t v;
    uint8_t w;
    uint8_t h;
    uint8_t hit_x;
    uint8_t hit_y;
    uint8_t hit_w;
    uint8_t hit_h;
} FlyingDemonFrame;

static const FlyingDemonFrame s_demon_frames[] = {
    { 0,   0, 64, 64, 2, 16, 59, 47 },
    { 64,  0, 64, 64, 4,  7, 53, 55 },
    { 128, 0, 48, 64, 3,  1, 43, 61 },
    { 176, 0, 64, 64, 4,  5, 54, 56 },
    { 0,  64, 48, 64, 2,  5, 45, 57 },
    { 48, 64, 80, 64, 5,  5, 66, 56 }
};

static const FlyingDemonFrame s_demon_projectile_frame = {
    0, 128, 32, 32
};

static uint16_t flying_demon_rand(void)
{
    s_demon_rand_seed = s_demon_rand_seed * 1103515245u + 12345u;
    return (uint16_t)((s_demon_rand_seed >> 16) & 0x7fffu);
}

/* Raíz cuadrada entera rápida sin FPU (para normalizar velocidad del proyectil) */
static int32_t isqrt(int32_t n)
{
    if (n <= 0)
        return 0;

    int32_t x = n;
    int32_t y = (x + 1) / 2;
    while (y < x)
    {
        x = y;
        y = (x + n / x) / 2;
    }
    return x;
}

void flying_demon_invalidate_texture_cache(void)
{
    s_demon_tim_loaded = 0;
}

uint8_t flying_demon_init(void)
{
    if (s_demon_tim_loaded)
        return 1;

    int result = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\FLYDEM.TIM", &s_demon_tim);
    if (result == 0)
    {
        s_demon_tim_loaded = 1;
        return 1;
    }

    printf("Error cargando FLYDEM.TIM (codigo %d)\n", result);
    return 0;
}

void flying_demon_setup(Enemy *enemy, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    enemy->type = ENEMY_FLYING_DEMON;
    enemy->weaponType = WEAPON_TYPE_PROJECTILE;
    enemy->active = 1;
    enemy->state = FLYING_DEMON_STATE_DORMANT;

    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->x = x;
    enemy->y = y;
    enemy->target_y = y;
    enemy->return_x = x;
    enemy->return_y = y;
    enemy->attack_start_x = x;
    enemy->attack_start_y = y;
    enemy->attack_timer = 0;
    enemy->attack_duration = 0;
    enemy->direction = 0; /* Mirando a la izquierda por defecto */

    enemy->hp = 50;
    enemy->max_hp = 50;
    enemy->damage = 10;
    enemy->exp = 20;
    enemy->level = 8;
    enemy->invulnerable_timer = 0;
    enemy->respawn_timer = 0;
    enemy->attack_cooldown_timer = 0;
    enemy->weapon_fired = 0; /* 0: proyectil siguiente; 1: melee siguiente. */
    enemy->category = ENEMY_CATEGORY_SUBENEMY;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_SUBENEMY;
    enemy->death_state = 0;

    enemy->col_w = FLYING_DEMON_COL_W;
    enemy->col_h = FLYING_DEMON_COL_H;
    enemy->weapon_offset = FLYING_DEMON_PROJECTILE_SIZE;

    /* Animación de vuelo inicial: sprites 1, 2, 3 (índices 0, 1, 2) */
    enemy->anim.w = FLYING_DEMON_SPRITE_W;
    enemy->anim.h = FLYING_DEMON_SPRITE_H;
    enemy->anim.u = 0;
    enemy->anim.v = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = 3;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = 8;
    enemy->anim.anim_dir = 1;

    /* Proyectil */
    enemy->projectile_active = 0;
    enemy->projectile_x_fp = 0;
    enemy->projectile_y_fp = 0;
    enemy->projectile_vx_fp = 0;
    enemy->projectile_vy_fp = 0;
}

/* Progreso normalizado de la trayectoria actual en Q8 (0..256). */
static int32_t flying_demon_motion_t_q8(const Enemy *enemy)
{
    if (enemy->attack_duration == 0)
        return 256;

    if (enemy->attack_timer >= enemy->attack_duration)
        return 256;

    return ((int32_t)enemy->attack_timer << 8) / (int32_t)enemy->attack_duration;
}

/* Interpolacion lineal con t en Q8 (0..256). */
static int32_t flying_demon_lerp_q8(int32_t from, int32_t to, int32_t t_q8)
{
    return from + (((to - from) * t_q8) >> 8);
}

/* Curva de salida suave: f(t) = t * (2 - t), t en Q8. Rapida al inicio,
 * desacelera al final (ideal para la embestida). */
static int32_t flying_demon_ease_out_q8(int32_t t_q8)
{
    return (t_q8 * (512 - t_q8)) >> 8;
}

/* Curva de entrada/salida suave: f(t) = t^2 * (3 - 2t), t en Q8.
 * Acelera y desacelera (ideal para el retorno a la posicion de vuelo). */
static int32_t flying_demon_ease_in_out_q8(int32_t t_q8)
{
    int32_t t2 = (t_q8 * t_q8) >> 8;
    return (t2 * (768 - (t_q8 << 1))) >> 8;
}

/* Arco vertical (parabola) que vale 0 en los extremos y arc_height en t=128. */
static int32_t flying_demon_arc_q8(int32_t t_q8, int32_t arc_height)
{
    int32_t curve = (t_q8 * (256 - t_q8)) >> 8; /* 0..64 */
    return (curve * arc_height) >> 6;
}

/* Posiciona al demonio a lo largo de la trayectoria de embestida
 * (attack_start -> target) o de retorno (attack_start -> return). */
static void flying_demon_apply_arc_motion(
    Enemy *enemy,
    int32_t dest_x,
    int32_t dest_y,
    int32_t eased_q8,
    int32_t arc_height)
{
    int32_t t_q8 = flying_demon_motion_t_q8(enemy);

    enemy->x = flying_demon_lerp_q8(enemy->attack_start_x, dest_x, eased_q8);
    enemy->y = flying_demon_lerp_q8(enemy->attack_start_y, dest_y, eased_q8)
             - flying_demon_arc_q8(t_q8, arc_height);
}

static void flying_demon_begin_attack_motion(Enemy *enemy, int32_t dest_x, int32_t dest_y, uint16_t duration)
{
    enemy->attack_start_x = enemy->x;
    enemy->attack_start_y = enemy->y;
    enemy->attack_timer = 0;
    enemy->attack_duration = duration;
    enemy->target_x = dest_x;
    enemy->target_y = dest_y;
}

static void flying_demon_update_flight_animation(Enemy *enemy)
{
    if (update_animation(&enemy->anim) && enemy->anim.current_frame == 0)
        audio_play_sfx(AUDIO_SFX_WING_FLY, SPEED_1X);
}

static int32_t clamp_demon_y(int32_t y, int32_t level_h)
{
    int32_t max_y = level_h - FLYING_DEMON_SPRITE_H;

    if (max_y < 0)
        max_y = 0;
    if (y < 0)
        return 0;
    if (y > max_y)
        return max_y;

    return y;
}

static int32_t clamp_demon_x(int32_t x, int32_t level_w)
{
    int32_t max_x = level_w - FLYING_DEMON_SPRITE_MAX_W;

    if (max_x < 0)
        max_x = 0;
    if (x < 0)
        return 0;
    if (x > max_x)
        return max_x;

    return x;
}

static void flying_demon_start_hover_rest(Enemy *enemy)
{
    enemy->state = FLYING_DEMON_STATE_HOVERING;
    enemy->attack_cooldown_timer = FLYING_DEMON_HOVER_TIME;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = 3;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = 8;
    enemy->anim.anim_dir = 1;
}

void flying_demon_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h)
{
    if (!enemy || !enemy->active)
        return;

    /* Actualizar movimiento rectilíneo del proyectil si está activo */
    if (enemy->projectile_active)
    {
        enemy->projectile_x_fp += enemy->projectile_vx_fp;
        enemy->projectile_y_fp += enemy->projectile_vy_fp;
    }

    switch (enemy->state)
    {
    case FLYING_DEMON_STATE_DORMANT:
    {
        update_animation(&enemy->anim);
        /* Esperar a que Many alcance las coordenadas objetivo */
        int32_t dx = many_x - enemy->initial_x;
        int32_t dy = many_y - enemy->initial_y;
        if (dx < 0)
            dx = -dx;
        if (dy < 0)
            dy = -dy;

        if (dx <= FLYING_DEMON_TRIGGER_DIST_X && dy <= FLYING_DEMON_TRIGGER_DIST_Y)
        {
            enemy->state = FLYING_DEMON_STATE_HOVERING;
            audio_play_sfx(AUDIO_SFX_WING_FLY, SPEED_1X);
            enemy->attack_cooldown_timer = FLYING_DEMON_HOVER_TIME;
            enemy->respawn_timer = 0;
            enemy->target_y = enemy->y;
            enemy->direction =
                (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;
        }
        break;
    }
    case FLYING_DEMON_STATE_HOVERING:
    {
        /* Animar aleteo alternado de vuelo: 1, 2, 3, 2, 1 */
        flying_demon_update_flight_animation(enemy);

        /* Movimiento perpetuo: oscilación suave en Y a altura que Many puede alcanzar */
        enemy->respawn_timer++;
        uint8_t wave = (uint8_t)((enemy->respawn_timer >> 3) & 7);
        /* Oscilación suave de 8 pasos: 0, 1, 2, 1, 0, -1, -2, -1 */
        static const int8_t hover_offsets[8] = {0, 1, 2, 1, 0, -1, -2, -1};
        enemy->y = enemy->target_y + hover_offsets[wave];

        /* Orientar hacia Many */
        enemy->direction = (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;

        /* Temporizador de ataque */
        if (enemy->attack_cooldown_timer > 0)
        {
            enemy->attack_cooldown_timer--;
        }
        else
        {
            enemy->return_x = enemy->x;
            enemy->return_y = enemy->y;
            enemy->target_y = enemy->return_y;

            if (enemy->weapon_fired)
            {
                audio_play_sfx(AUDIO_SFX_WING_FLY, SPEED_1X);
                flying_demon_begin_attack_motion(
                    enemy,
                    clamp_demon_x(
                        many_x + 8 - FLYING_DEMON_COL_W / 2,
                        level_w),
                    clamp_demon_y(
                        many_y + 24 - FLYING_DEMON_COL_H / 2,
                        level_h),
                    FLYING_DEMON_LUNGE_FRAMES);
                enemy->state = FLYING_DEMON_STATE_ATTACK_RECOVERY;
                enemy->anim.current_frame = 0;
                enemy->anim.total_frames = 3;
                enemy->anim.anim_timer = 0;
                enemy->anim.anim_speed = 8;
                enemy->anim.anim_dir = 1;
            }
            else
            {
                /* La secuencia de ataque comienza en el sprite 4. */
                enemy->state = FLYING_DEMON_STATE_CHARGING;
                enemy->anim.current_frame = 3; /* Sprite 4 (índice 3) */
                enemy->anim.anim_timer = 0;
                enemy->anim.anim_speed = 10;
                enemy->attack_cooldown_timer = 0;
            }
        }
        break;
    }

    case FLYING_DEMON_STATE_CHARGING:
    {
        /* Avanzar del sprite 4 al sprite 5 y cargar. */
        if (enemy->anim.current_frame < 4)
        {
            enemy->anim.anim_timer++;
            if (enemy->anim.anim_timer >= enemy->anim.anim_speed)
            {
                enemy->anim.anim_timer = 0;
                enemy->anim.current_frame++;
                if (enemy->anim.current_frame == 4)
                {
                    enemy->attack_cooldown_timer = FLYING_DEMON_CHARGE_SHAKE_TIME;
                }
            }
        }
        else
        {
            /* Efecto de temblor: alternar posición Y en ±2 píxeles */
            if (enemy->attack_cooldown_timer > 0)
            {
                enemy->attack_cooldown_timer--;

                if (enemy->attack_cooldown_timer & 2)
                    enemy->y = enemy->target_y - 2;
                else
                    enemy->y = enemy->target_y + 2;

                /* Al terminar la carga, el ataque usa el sprite 6. */
                if (enemy->attack_cooldown_timer == 0)
                {
                    enemy->y = enemy->target_y;
                    enemy->state = FLYING_DEMON_STATE_ATTACKING;
                    enemy->anim.current_frame = 5;
                    enemy->anim.anim_timer = 0;

                    /* Calcular vector director hacia el centro de Many */
                    enemy->direction = (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;
                    int32_t origin_x = enemy->x + (enemy->direction ? (FLYING_DEMON_SPRITE_W - 16) : 0);
                    int32_t origin_y = enemy->y + 16;
                    int32_t target_x = many_x + 8;
                    int32_t target_y = many_y + 24;

                    int32_t dx = target_x - (origin_x + FLYING_DEMON_PROJECTILE_SIZE / 2);
                    int32_t dy = target_y - (origin_y + FLYING_DEMON_PROJECTILE_SIZE / 2);

                    int32_t dist = isqrt(dx * dx + dy * dy);
                    if (dist == 0)
                        dist = 1;

                    /* Velocidad constante dirigida a Many */
                    int32_t speed_fp = FLYING_DEMON_PROJECTILE_SPEED << FLYING_DEMON_FP_SHIFT;
                    enemy->projectile_vx_fp = (dx * speed_fp) / dist;
                    enemy->projectile_vy_fp = (dy * speed_fp) / dist;

                    enemy->projectile_x_fp = origin_x << FLYING_DEMON_FP_SHIFT;
                    enemy->projectile_y_fp = origin_y << FLYING_DEMON_FP_SHIFT;
                    enemy->projectile_active = 1;
                    audio_play_sfx(AUDIO_SFX_FIREBRND, SPEED_1X);
                }
            }
        }
        break;
    }

    case FLYING_DEMON_STATE_ATTACKING:
    {
        if (!enemy->projectile_active)
        {
            enemy->weapon_fired = 1;
            enemy->y = enemy->target_y;
            flying_demon_start_hover_rest(enemy);
        }
        break;
    }

    case FLYING_DEMON_STATE_ATTACK_RECOVERY:
    {
        flying_demon_update_flight_animation(enemy);

        /* Embestida con ease-out y arco: rapida al inicio, frena al llegar */
        if (enemy->attack_timer < enemy->attack_duration)
            enemy->attack_timer++;

        int32_t t_q8 = flying_demon_motion_t_q8(enemy);
        flying_demon_apply_arc_motion(
            enemy,
            enemy->target_x,
            enemy->target_y,
            flying_demon_ease_out_q8(t_q8),
            FLYING_DEMON_LUNGE_ARC_HEIGHT);

        enemy->direction = (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;

        if (enemy->attack_timer >= enemy->attack_duration)
        {
            enemy->x = enemy->target_x;
            enemy->y = enemy->target_y;

            int32_t available_width = level_w - FLYING_DEMON_SPRITE_MAX_W;
            if (available_width < 0)
                available_width = 0;

            int32_t return_x = (int32_t)(
                flying_demon_rand() % (available_width + 1));

            enemy->return_x = clamp_demon_x(return_x, level_w);

            /* Regresar a otra zona segura del área, no necesariamente al origen. */
            flying_demon_begin_attack_motion(
                enemy,
                enemy->return_x,
                enemy->return_y,
                FLYING_DEMON_RETURN_FRAMES);
            enemy->state = FLYING_DEMON_STATE_RETURNING;
        }
        break;
    }
    case FLYING_DEMON_STATE_RETURNING:
    {
        flying_demon_update_flight_animation(enemy);

        /* Retorno con ease-in-out y arco suave hacia la nueva zona de vuelo. */
        if (enemy->attack_timer < enemy->attack_duration)
            enemy->attack_timer++;

        int32_t t_q8 = flying_demon_motion_t_q8(enemy);
        flying_demon_apply_arc_motion(
            enemy,
            enemy->return_x,
            enemy->return_y,
            flying_demon_ease_in_out_q8(t_q8),
            FLYING_DEMON_RETURN_ARC_HEIGHT);

        enemy->direction = (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;

        if (enemy->attack_timer >= enemy->attack_duration)
        {
            enemy->x = enemy->return_x;
            enemy->y = enemy->return_y;
            enemy->target_y = enemy->return_y;
            enemy->target_x = enemy->return_x;
            enemy->weapon_fired = 0;
            flying_demon_start_hover_rest(enemy);
            enemy->respawn_timer = 0;
        }
        break;
    }
    default:
        break;
    }
}

void flying_demon_get_hitbox(
    const Enemy *enemy,
    int32_t *out_x,
    int32_t *out_y,
    int32_t *out_w,
    int32_t *out_h)
{
    if (!enemy)
        return;

    uint8_t frame = enemy->anim.current_frame;
    if (frame >= (sizeof(s_demon_frames) / sizeof(s_demon_frames[0])))
        frame = (sizeof(s_demon_frames) / sizeof(s_demon_frames[0])) - 1;

    const FlyingDemonFrame *sprite = &s_demon_frames[frame];
    int32_t hit_x = sprite->hit_x;

    if (!enemy->direction)
        hit_x = sprite->w - sprite->hit_x - sprite->hit_w;

    if (out_x)
        *out_x = enemy->x + hit_x;
    if (out_y)
        *out_y = enemy->y + sprite->hit_y;
    if (out_w)
        *out_w = sprite->hit_w;
    if (out_h)
        *out_h = sprite->hit_h;
}

void flying_demon_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active)
        return;

    int32_t screen_x = enemy->x - cam_x;
    int32_t screen_y = enemy->y - cam_y;

    /* Renderizar demonio solo si es visible en pantalla */
    uint8_t frame = enemy->anim.current_frame;
    if (frame >= (sizeof(s_demon_frames) / sizeof(s_demon_frames[0])))
        frame = (sizeof(s_demon_frames) / sizeof(s_demon_frames[0])) - 1;

    const FlyingDemonFrame *sprite = &s_demon_frames[frame];

    if (s_demon_tim_loaded &&
        screen_x < SCREEN_XRES &&
        screen_x + sprite->w > 0 &&
        screen_y < SCREEN_YRES &&
        screen_y + sprite->h > 0)
    {
        uint8_t r = 128, g = 128, b = 128;
        if (enemy->invulnerable_timer > 0 && (enemy->invulnerable_timer & 2))
        {
            r = 255;
            g = 64;
            b = 64;
        }

        render_poly_ft4_z(
            s_demon_tim,
            screen_x,
            screen_y,
            sprite->w,
            sprite->h,
            sprite->u,
            sprite->v,
            r, g, b,
            enemy->direction ? 0 : 1, 0, Z_ENEMY);
    }

    /* Renderizar proyectil si está activo. */
    if (enemy->projectile_active)
    {
        int32_t proj_screen_x = (enemy->projectile_x_fp >> FLYING_DEMON_FP_SHIFT) - cam_x;
        int32_t proj_screen_y = (enemy->projectile_y_fp >> FLYING_DEMON_FP_SHIFT) - cam_y;

        if (proj_screen_x < SCREEN_XRES &&
            proj_screen_x + FLYING_DEMON_PROJECTILE_SIZE > 0 &&
            proj_screen_y < SCREEN_YRES &&
            proj_screen_y + FLYING_DEMON_PROJECTILE_SIZE > 0)
        {
            /* Proyectil de roca/energía demoníaca: núcleo naranja brillante con borde ocre */
            render_poly_ft4_z(
                s_demon_tim,
                proj_screen_x,
                proj_screen_y,
                s_demon_projectile_frame.w,
                s_demon_projectile_frame.h,
                s_demon_projectile_frame.u,
                s_demon_projectile_frame.v,
                128, 128, 128, 0, 0, Z_ENEMY_WEAPON);
        }
    }
}
