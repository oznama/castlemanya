#include "bat.h"
#include <stdio.h>
#include <stdlib.h>
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../graphics/animation.h"

#define BAT_SPRITE_W 32
#define BAT_SPRITE_H 32
#define BAT_TRIGGER_DIST_X 120
#define BAT_TRIGGER_DIST_Y 140
#define BAT_SPEED 2

static CD_TEXTURE s_bat_tim;
static uint8_t s_bat_tim_loaded = 0;

void bat_invalidate_texture_cache(void)
{
    s_bat_tim_loaded = 0;
}

uint8_t bat_init(void)
{
    if (s_bat_tim_loaded)
        return 1;

    int result = cd_load_image("\\ASSETS\\IMG\\ENEMIES\\BAT.TIM", &s_bat_tim);
    if (result == 0)
    {
        s_bat_tim_loaded = 1;
        return 1;
    }

    printf("Error cargando BAT.TIM (codigo %d)\n", result);
    return 0;
}

void bat_setup(Enemy *enemy, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    enemy->type = ENEMY_BAT;
    enemy->active = 1;
    enemy->state = BAT_STATE_HANGING;
    enemy->x = x;
    enemy->y = y;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->direction = 0; /* Por defecto mirando a la izquierda */

    enemy->hp = 1;
    enemy->max_hp = 1;
    enemy->damage = 1;
    enemy->exp = 1;
    enemy->level = 1;
    enemy->invulnerable_timer = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;

    enemy->col_w = BAT_SPRITE_W;
    enemy->col_h = BAT_SPRITE_H;
    enemy->anim.w = BAT_SPRITE_W;
    enemy->anim.h = BAT_SPRITE_H;
    enemy->anim.u = 0;
    enemy->anim.v = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = 1;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = 1;
    enemy->anim.anim_dir = 1;
}

void bat_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h)
{
    if (!enemy || !enemy->active)
        return;

    (void)level_h;

    switch (enemy->state)
    {
    case BAT_STATE_HANGING:
    {
        /* Mientras Many no se acerque, se mantiene en reposo pegado al techo */
        int32_t dist_x = many_x - enemy->x;
        if (dist_x < 0)
            dist_x = -dist_x;

        int32_t diff_y = many_y - enemy->y;

        /* Si Many se encuentra cerca horizontalmente y está debajo o a su nivel */
        if (dist_x <= BAT_TRIGGER_DIST_X && diff_y >= -16 && diff_y <= BAT_TRIGGER_DIST_Y)
        {
            /* Pasar de reposo a despertar (transición a vuelo) */
            enemy->state = BAT_STATE_WAKING;
            enemy->direction = (many_x >= enemy->x) ? 1 : 0;
            /* Guardar la altura fija del objetivo al momento de la detección (no cambia si Many salta) */
            enemy->velocity_y = (int16_t)(many_y + 8);
            enemy->anim.u = 32;
            enemy->anim.v = 0;
            enemy->anim.current_frame = 0;
            enemy->anim.total_frames = 2;
            enemy->anim.anim_timer = 0;
            enemy->anim.anim_speed = 6;
            enemy->anim.anim_dir = 1;
        }
        break;
    }

    case BAT_STATE_WAKING:
    {
        /* Reproducir los 3 frames de transición de reposo a vuelo */
        enemy->anim.anim_timer++;
        if (enemy->anim.anim_timer >= enemy->anim.anim_speed)
        {
            enemy->anim.anim_timer = 0;
            enemy->anim.current_frame++;
            if (enemy->anim.current_frame >= enemy->anim.total_frames)
            {
                /* Transición completada: pasar a vuelo */
                enemy->state = BAT_STATE_FLYING;
                enemy->velocity_x = enemy->direction ? BAT_SPEED : -BAT_SPEED;
                enemy->anim.u = 96;
                enemy->anim.v = 0;
                enemy->anim.current_frame = 0;
                enemy->anim.total_frames = 3;
                enemy->anim.anim_timer = 0;
                enemy->anim.anim_speed = 4;
                enemy->anim.anim_dir = 1;
            }
        }
        break;
    }

    case BAT_STATE_FLYING:
    {
        /* Movimiento horizontal continuo en la dirección fijada */
        enemy->x += enemy->velocity_x;

        /* Descenso/ascenso continuo y fluido hacia la altura fijada en la detección */
        int32_t target_y = (int32_t)enemy->velocity_y;
        if (enemy->y < target_y)
        {
            enemy->y += 1;
            if (enemy->y > target_y)
                enemy->y = target_y;
        }
        else if (enemy->y > target_y)
        {
            enemy->y -= 1;
            if (enemy->y < target_y)
                enemy->y = target_y;
        }

        /* Actualizar animación con aleteo alternado (ida y vuelta continuo) */
        update_animation(&enemy->anim);

        /* Si sale del nivel horizontalmente, se desactiva */
        if (enemy->x < -BAT_SPRITE_W  || enemy->x > level_w + BAT_SPRITE_W )
        {
            enemy->active = 0;
        }
        break;
    }

    case BAT_STATE_DEFEATED:
        enemy->velocity_x = 0;
        enemy->anim.anim_timer++;

        if (enemy->anim.anim_timer >= enemy->anim.anim_speed)
        {
            enemy->anim.anim_timer = 0;

            if (enemy->anim.current_frame + 1 < enemy->anim.total_frames)
                enemy->anim.current_frame++;
        }
        break;

    default:
        break;
    }
}

void bat_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active || !s_bat_tim_loaded)
        return;

    int32_t screen_x = enemy->x - cam_x;
    int32_t screen_y = enemy->y - cam_y;

    /* Culling de pantalla: solo renderizar si es visible */
    if (screen_x < SCREEN_XRES && screen_x + BAT_SPRITE_W  > 0 &&
        screen_y < SCREEN_YRES && screen_y + BAT_SPRITE_H > 0)
    {
        /* Parpadeo visual si recibió daño */
        uint8_t r = 50, g = 50, b = 50;
        if (enemy->invulnerable_timer > 0 && (enemy->invulnerable_timer & 2))
        {
            r = 255;
            g = 64;
            b = 64;
        }

        uint8_t u = (uint8_t)(enemy->anim.u + enemy->anim.current_frame * BAT_SPRITE_W);
        uint8_t v = (uint8_t)enemy->anim.v;

        /* Invertir horizontalmente según la dirección:
         * El sprite base mira hacia la izquierda. Si direction == 1 (derecha), volteamos (rotateu = 1).
         */
        render_poly_ft4_z(
            s_bat_tim,
            screen_x,
            screen_y,
            BAT_SPRITE_W,
            BAT_SPRITE_H,
            u,
            v,
            r, g, b,
            enemy->direction ? 0 : 1, 0, Z_ENEMY);
    }
}

void bat_start_death(Enemy *enemy)
{
    if (!enemy)
        return;

    enemy->state = BAT_STATE_DEFEATED;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->anim.u = 0;
    enemy->anim.v = 32;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = 6;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = 5;
    enemy->anim.anim_dir = 1;
}