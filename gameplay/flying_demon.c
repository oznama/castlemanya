#include "flying_demon.h"
#include <stdio.h>
#include <stdlib.h>
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../graphics/animation.h"

#define FLYING_DEMON_SPRITE_W 64
#define FLYING_DEMON_SPRITE_H 64
#define FLYING_DEMON_COL_W 32
#define FLYING_DEMON_COL_H 48

#define FLYING_DEMON_PROJECTILE_SIZE 32
#define FLYING_DEMON_FP_SHIFT 8

/* Temporizadores (en frames, 60fps) */
#define FLYING_DEMON_HOVER_TIME 180       /* ~3 segundos volando antes de atacar */
#define FLYING_DEMON_CHARGE_SHAKE_TIME 90 /* ~1.5 segundos temblando en sprite 6 */

/* Velocidades */
#define FLYING_DEMON_PROJECTILE_SPEED 3 /* Píxeles por frame */
#define FLYING_DEMON_LUNGE_SPEED_X 5
#define FLYING_DEMON_LUNGE_SPEED_Y 4
#define FLYING_DEMON_RETURN_SPEED_Y 2

/* Radio de activación cuando Many llega a las coordenadas */
#define FLYING_DEMON_TRIGGER_DIST_X 200
#define FLYING_DEMON_TRIGGER_DIST_Y 140

static CD_TEXTURE s_demon_tim;
static uint8_t s_demon_tim_loaded = 0;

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

uint8_t flying_demon_init(void)
{
    if (s_demon_tim_loaded)
        return 1;

    int result = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\EARTHDEM.TIM", &s_demon_tim);
    if (result == 0)
    {
        s_demon_tim_loaded = 1;
        return 1;
    }

    printf("Error cargando EARTHDEM.TIM (codigo %d)\n", result);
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
    enemy->return_y = y;
    enemy->direction = 0; /* Mirando a la izquierda por defecto */

    enemy->hp = 28;
    enemy->max_hp = 28;
    enemy->damage = 10;
    enemy->exp = 80;
    enemy->invulnerable_timer = 0;
    enemy->respawn_timer = 0;
    enemy->attack_cooldown_timer = 0;
    enemy->category = ENEMY_CATEGORY_SUBENEMY;
    enemy->has_custom_death = 0;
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

static int32_t approach(int32_t value, int32_t target, int32_t step)
{
    if (value < target)
        return value + ((target - value < step) ? target - value : step);

    if (value > target)
        return value - ((value - target < step) ? value - target : step);

    return value;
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

void flying_demon_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h)
{
    if (!enemy || !enemy->active)
        return;

    (void)level_w;
    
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
            enemy->attack_cooldown_timer = 0;
            enemy->respawn_timer = 0;
            enemy->direction =
                (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;
        }
        break;
    }
    case FLYING_DEMON_STATE_HOVERING:
    {
        /* Animar aleteo alternado de vuelo: 1, 2, 3, 2, 1 */
        update_animation(&enemy->anim);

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
            /* Iniciar secuencia de ataque: frames 4, 5, 6 */
            enemy->return_y = enemy->y;
            enemy->target_y = enemy->return_y;
            enemy->state = FLYING_DEMON_STATE_CHARGING;
            enemy->anim.current_frame = 3; /* Sprite 4 (índice 3) */
            enemy->anim.anim_timer = 0;
            enemy->anim.anim_speed = 10;
            enemy->attack_cooldown_timer = 0;
        }
        break;
    }

    case FLYING_DEMON_STATE_CHARGING:
    {
        /* Avanzar de sprite 4 a 5 y finalmente a 6 */
        if (enemy->anim.current_frame < 5) /* Sprites 4 y 5 */
        {
            enemy->anim.anim_timer++;
            if (enemy->anim.anim_timer >= enemy->anim.anim_speed)
            {
                enemy->anim.anim_timer = 0;
                enemy->anim.current_frame++;
                if (enemy->anim.current_frame == 5) /* Sprite 6 alcanzado */
                {
                    enemy->attack_cooldown_timer = FLYING_DEMON_CHARGE_SHAKE_TIME;
                }
            }
        }
        else /* Sprite 6 (índice 5): cargando y temblando */
        {
            /* Efecto de temblor: alternar posición Y en ±2 píxeles */
            if (enemy->attack_cooldown_timer > 0)
            {
                enemy->attack_cooldown_timer--;

                if (enemy->attack_cooldown_timer & 2)
                    enemy->y = enemy->target_y - 2;
                else
                    enemy->y = enemy->target_y + 2;

                /* Al terminar de cargar en sprite 6, disparar proyectil */
                if (enemy->attack_cooldown_timer == 0)
                {
                    enemy->y = enemy->target_y;
                    enemy->state = FLYING_DEMON_STATE_ATTACKING;
                    enemy->anim.current_frame = 6; /* Sprite 7 (índice 6) */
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
                }
            }
        }
        break;
    }

    case FLYING_DEMON_STATE_ATTACKING:
    {
        if (!enemy->projectile_active)
        {
            enemy->state = FLYING_DEMON_STATE_ATTACK_RECOVERY;
            enemy->target_x = many_x + 8 - FLYING_DEMON_COL_W / 2;
            enemy->target_y = clamp_demon_y(many_y + 24 - FLYING_DEMON_COL_H / 2, level_h);
            enemy->anim.current_frame = 0;
            enemy->anim.total_frames = 3;
            enemy->anim.anim_timer = 0;
            enemy->anim.anim_speed = 8;
            enemy->anim.anim_dir = 1;
        }
        break;
    }

    case FLYING_DEMON_STATE_ATTACK_RECOVERY:
    {
        update_animation(&enemy->anim);

        enemy->x = approach(enemy->x, enemy->target_x, FLYING_DEMON_LUNGE_SPEED_X);
        enemy->y = approach(enemy->y, enemy->target_y, FLYING_DEMON_LUNGE_SPEED_Y);
        enemy->direction = (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;

        if (enemy->x == enemy->target_x && enemy->y == enemy->target_y)
        {
            enemy->target_y = enemy->return_y;
            enemy->state = FLYING_DEMON_STATE_RETURNING;
        }
        break;
    }
    case FLYING_DEMON_STATE_RETURNING:
    {
        update_animation(&enemy->anim);
        enemy->y = approach(enemy->y, enemy->return_y, FLYING_DEMON_RETURN_SPEED_Y);
        enemy->direction = (many_x >= enemy->x + FLYING_DEMON_SPRITE_W / 2) ? 1 : 0;

        if (enemy->y == enemy->return_y)
        {
            enemy->state = FLYING_DEMON_STATE_HOVERING;
            enemy->target_y = enemy->return_y;
            enemy->attack_cooldown_timer = FLYING_DEMON_HOVER_TIME;
            enemy->respawn_timer = 0;
        }
        break;
    }
    default:
        break;
    }
}

void flying_demon_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active)
        return;

    int32_t screen_x = enemy->x - cam_x;
    int32_t screen_y = enemy->y - cam_y;

    /* Renderizar demonio solo si es visible en pantalla */
    uint8_t frame = enemy->anim.current_frame;
    if (frame > 6)
        frame = 6;

    static const uint8_t frame_u[8] = {0, 64, 128, 192, 0, 64, 128, 224};
    static const uint8_t frame_v[8] = {0, 0, 0, 0, 64, 64, 64, 64};

    uint32_t frame_w = (frame == 6) ? 68 : FLYING_DEMON_SPRITE_W;

    if (s_demon_tim_loaded &&
        screen_x < SCREEN_XRES &&
        screen_x + (int32_t)frame_w > 0 &&
        screen_y < SCREEN_YRES &&
        screen_y + FLYING_DEMON_SPRITE_H > 0)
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
            frame_w,
            FLYING_DEMON_SPRITE_H,
            frame_u[frame],
            frame_v[frame],
            r, g, b,
            enemy->direction ? 0 : 1, 0, Z_ENEMY);
    }

    /* Renderizar proyectil si está activo (rectángulo de 32x32) */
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
                FLYING_DEMON_PROJECTILE_SIZE,
                FLYING_DEMON_PROJECTILE_SIZE,
                frame_u[7],
                frame_v[7],
                128, 128, 128, 0, 0, Z_ENEMY_WEAPON);
        }
    }
}
