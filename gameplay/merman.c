#include "merman.h"
#include "enemy_spawn.h"

#include <stdio.h>

#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_generator.h"
#include "../helpers/level/level_manager.h"

#define MERMAN_JUMP_HEIGHT 160
#define MERMAN_JUMP_DURATION 64
#define MERMAN_FRAME_COUNT 8
#define MERMAN_ANIM_SPEED 6
#define MERMAN_LANDING_SLOW_INTERVAL 8
#define MERMAN_LANDING_SLOW_STEP 4
#define MERMAN_LANDING_STOP_SPEED 46
#define MERMAN_FADE_DURATION_FRAMES 120
#define MERMAN_RESPAWN_MIN_FRAMES 120
#define MERMAN_RESPAWN_RANGE_FRAMES 181
#define MERMAN_ALPHA_FULL 128

static CD_TEXTURE s_merman_tim;
static uint8_t s_merman_tim_loaded;

void merman_invalidate_texture_cache(void)
{
    s_merman_tim_loaded = 0;
}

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
    enemy->state = MERMAN_STATE_JUMPING;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->direction = 0;
    enemy->weapon_fired = 0;
    enemy->projectile_active = 0;

    enemy->hp = 2;
    enemy->max_hp = 2;
    enemy->damage = 1;
    enemy->exp = 1;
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

static void merman_animate(Enemy *enemy)
{
    if (enemy->anim.anim_speed == 255)
        return;

    enemy->anim.anim_timer++;
    if (enemy->anim.anim_timer >= enemy->anim.anim_speed)
    {
        enemy->anim.anim_timer = 0;
        enemy->anim.current_frame =
            (uint8_t)(
                (enemy->anim.current_frame + 1) %
                MERMAN_FRAME_COUNT);
    }
}

static void merman_start_jump(Enemy *enemy)
{
    enemy->state = MERMAN_STATE_JUMPING;
    enemy->y = enemy->initial_y;
    enemy->attack_timer = 0;
    enemy->respawn_timer = 0;
    enemy->velocity_y = 0;
    enemy->hp = enemy->max_hp;
    enemy->invulnerable_timer = 0;
    enemy->hit_this_attack = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = MERMAN_ANIM_SPEED;
}

void merman_begin_respawn(Enemy *enemy)
{
    if (!enemy)
        return;

    enemy->active = 1;
    enemy->is_dying = 0;
    enemy->state = MERMAN_STATE_RESPAWN_WAIT;
    enemy->respawn_timer =
        MERMAN_RESPAWN_MIN_FRAMES +
        (uint16_t)(
            enemy_spawn_random() %
            MERMAN_RESPAWN_RANGE_FRAMES);
    enemy->attack_timer = 0;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->projectile_active = 0;
}

static void merman_update_jump(
    Enemy *enemy,
    const DynamicLevel *level)
{
    uint16_t time = enemy->attack_timer;
    int32_t jump_offset =
        (4 * MERMAN_JUMP_HEIGHT *
         (int32_t)time *
         (MERMAN_JUMP_DURATION - (int32_t)time)) >> 12;
    int32_t desired_y = enemy->initial_y - jump_offset;
    int32_t x = enemy->x;
    int32_t y = enemy->y;
    int32_t vx = 0;
    int32_t vy = desired_y - y;
    bool grounded = false;

    if (level)
    {
        level_resolve_entity_collision(
            level,
            &x,
            &y,
            &vx,
            &vy,
            MERMAN_SPRITE_W,
            MERMAN_SPRITE_H,
            -1,
            &grounded);
    }
    else
    {
        y = desired_y;
    }

    enemy->x = x;
    enemy->y = y;
    enemy->velocity_y = (int16_t)vy;

    if (grounded &&
        time >= (MERMAN_JUMP_DURATION / 2))
    {
        enemy->state = MERMAN_STATE_LANDING;
        enemy->attack_timer = 0;
        enemy->anim.anim_timer = 0;
        enemy->anim.anim_speed = MERMAN_ANIM_SPEED;
        return;
    }

    merman_animate(enemy);
    enemy->attack_timer++;

    if (enemy->attack_timer >= MERMAN_JUMP_DURATION)
    {
        enemy->y = enemy->initial_y;
        merman_begin_respawn(enemy);
    }
}

static void merman_respawn(
    Enemy *enemy,
    const DynamicLevel *level)
{
    if (!level)
        return;

    int32_t camera_x = 0;
    int32_t camera_y = 0;
    level_get_camera_pos(level, &camera_x, &camera_y);
    (void)camera_y;

    enemy->x = enemy_spawn_choose_x_in_view(
        camera_x,
        level->camera.viewport_w,
        (int32_t)level->pixel_width,
        MERMAN_SPRITE_W,
        enemy->x);
    enemy->direction = (camera_x + SCREEN_XRES / 2) >= enemy->x
        ? 1
        : 0;
    merman_start_jump(enemy);
}

void merman_update(
    Enemy *enemy,
    int32_t many_x,
    int32_t many_y,
    int32_t level_w,
    int32_t level_h)
{
    if (!enemy || !enemy->active || enemy->is_dying)
        return;

    const DynamicLevel *level =
        level_manager_get_current_level();
    (void)many_x;
    (void)many_y;
    (void)level_w;
    (void)level_h;

    switch (enemy->state)
    {
    case MERMAN_STATE_JUMPING:
        merman_update_jump(enemy, level);
        break;

    case MERMAN_STATE_LANDING:
        merman_animate(enemy);
        enemy->attack_timer++;
        if ((enemy->attack_timer % MERMAN_LANDING_SLOW_INTERVAL) == 0)
        {
            if (enemy->anim.anim_speed <
                MERMAN_LANDING_STOP_SPEED - MERMAN_LANDING_SLOW_STEP)
            {
                enemy->anim.anim_speed +=
                    MERMAN_LANDING_SLOW_STEP;
            }
            else
            {
                enemy->anim.anim_speed = 255;
                enemy->anim.anim_timer = 0;
                enemy->state = MERMAN_STATE_FADING;
                enemy->attack_timer = 0;
            }
        }
        break;

    case MERMAN_STATE_FADING:
        if (enemy->attack_timer <
            MERMAN_FADE_DURATION_FRAMES - 1)
        {
            enemy->attack_timer++;
        }
        else
        {
            merman_begin_respawn(enemy);
        }
        break;

    case MERMAN_STATE_RESPAWN_WAIT:
        if (enemy->respawn_timer > 0)
        {
            enemy->respawn_timer--;
        }
        else
        {
            merman_respawn(enemy, level);
        }
        break;

    default:
        merman_start_jump(enemy);
        break;
    }
}

void merman_render(
    Enemy *enemy,
    int32_t cam_x,
    int32_t cam_y)
{
    if (!enemy ||
        !enemy->active ||
        !s_merman_tim_loaded ||
        enemy->state == MERMAN_STATE_RESPAWN_WAIT)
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

    uint8_t alpha = MERMAN_ALPHA_FULL;

    if (enemy->state == MERMAN_STATE_FADING)
    {
        uint32_t remaining =
            MERMAN_FADE_DURATION_FRAMES -
            enemy->attack_timer;

        alpha = (uint8_t)(
            (remaining * MERMAN_ALPHA_FULL) /
            MERMAN_FADE_DURATION_FRAMES);

        if (alpha > 0 && (enemy->attack_timer & 4))
            return;
    }

    uint8_t r = alpha;
    uint8_t g = alpha;
    uint8_t b = alpha;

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

uint8_t merman_is_contact_active(const Enemy *enemy)
{
    return enemy &&
        enemy->active &&
        !enemy->is_dying &&
        enemy->state != MERMAN_STATE_FADING &&
        enemy->state != MERMAN_STATE_RESPAWN_WAIT;
}

uint8_t merman_take_damage(Enemy *enemy, uint16_t damage)
{
    if (!merman_is_contact_active(enemy) ||
        enemy->invulnerable_timer > 0)
    {
        return 0;
    }

    enemy->hp -= (int16_t)damage;
    enemy->invulnerable_timer = 10;

    if (enemy->hp <= 0)
    {
        enemy->hp = 0;
        enemy_begin_death(enemy);
        return 1;
    }

    return 0;
}
