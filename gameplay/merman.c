#include "merman.h"
#include "enemy_spawn.h"

#include <stdio.h>

#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

#define MERMAN_JUMP_HEIGHT 160
#define MERMAN_JUMP_DURATION 64
#define MERMAN_FRAME_COUNT 8
#define MERMAN_ANIM_SPEED 6

static CD_TEXTURE s_merman_tim;
static uint8_t s_merman_tim_loaded;

uint8_t merman_init(void)
{
    if (s_merman_tim_loaded)
        return 1;

    int result = cd_load_image(
        "\\ASSETS\\IMG\\ENEMIES\\MERMAN.TIM",
        &s_merman_tim);

    if (result == 0)
    {
        s_merman_tim_loaded = 1;
        return 1;
    }

    printf("Error cargando MERMAN.TIM (codigo %d)\n", result);
    return 0;
}

void merman_setup(Enemy *enemy, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    enemy->type = ENEMY_MERMAN;
    enemy->weaponType = WEAPON_TYPE_NONE;
    enemy->active = 1;
    enemy->x = x;
    enemy->y = y;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->attack_timer = 0;
    enemy->attack_duration = MERMAN_JUMP_DURATION;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->direction = 0;
    enemy->weapon_fired = 0;
    enemy->projectile_active = 0;

    enemy->hp = 2;
    enemy->max_hp = 2;
    enemy->damage = 1;
    enemy->exp = 5;
    enemy->level = 1;
    enemy->invulnerable_timer = 0;
    enemy->hit_this_attack = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;

    enemy->col_w = MERMAN_SPRITE_W;
    enemy->col_h = MERMAN_SPRITE_H;
    enemy->anim.w = MERMAN_SPRITE_W;
    enemy->anim.h = MERMAN_SPRITE_H;
    enemy->anim.u = 0;
    enemy->anim.v = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = MERMAN_FRAME_COUNT;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = MERMAN_ANIM_SPEED;
    enemy->anim.anim_dir = 1;
}

void merman_update(
    Enemy *enemy,
    int32_t many_x,
    int32_t many_y,
    int32_t level_w,
    int32_t level_h)
{
    if (!enemy || !enemy->active)
        return;

    (void)many_y;
    (void)level_h;

    uint16_t time = enemy->attack_timer;
    int32_t jump_offset =
        (4 * MERMAN_JUMP_HEIGHT *
         (int32_t)time *
         (MERMAN_JUMP_DURATION - (int32_t)time)) >> 12;

    enemy->y = enemy->initial_y - jump_offset;
    enemy->anim.anim_timer++;

    if (enemy->anim.anim_timer >= MERMAN_ANIM_SPEED)
    {
        enemy->anim.anim_timer = 0;
        enemy->anim.current_frame =
            (uint8_t)(
                (enemy->anim.current_frame + 1) %
                MERMAN_FRAME_COUNT);
    }

    enemy->attack_timer++;
    if (enemy->attack_timer >= MERMAN_JUMP_DURATION)
    {
        enemy->x = enemy_spawn_choose_x_near_player(
            many_x,
            level_w,
            MERMAN_SPRITE_W,
            enemy->x);
        enemy->y = enemy->initial_y;
        enemy->attack_timer = 0;
        enemy->direction = many_x >= enemy->x ? 1 : 0;
    }
}

void merman_render(
    Enemy *enemy,
    int32_t cam_x,
    int32_t cam_y)
{
    if (!enemy || !enemy->active || !s_merman_tim_loaded)
        return;

    int32_t screen_x = enemy->x - cam_x;
    int32_t screen_y = enemy->y - cam_y;

    if (screen_x >= SCREEN_XRES ||
        screen_x + MERMAN_SPRITE_W <= 0 ||
        screen_y >= SCREEN_YRES ||
        screen_y + MERMAN_SPRITE_H <= 0)
    {
        return;
    }

    uint8_t r = 128;
    uint8_t g = 128;
    uint8_t b = 128;

    if (enemy->invulnerable_timer > 0 &&
        (enemy->invulnerable_timer & 2))
    {
        r = 255;
        g = 64;
        b = 64;
    }

    render_poly_ft4_z(
        s_merman_tim,
        screen_x,
        screen_y,
        MERMAN_SPRITE_W,
        MERMAN_SPRITE_H,
        (uint8_t)(enemy->anim.current_frame *
                  MERMAN_SPRITE_W),
        0,
        r,
        g,
        b,
        enemy->direction ? 0 : 1,
        0,
        Z_ENEMY);
}
