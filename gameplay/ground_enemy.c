#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#include "ground_enemy.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_generator.h"
#include "../helpers/level/level_manager.h"

#define GROUND_ENEMY_FRAME_W 32
#define GROUND_ENEMY_FRAME_H 64
#define GROUND_ENEMY_FRAMES 4
#define GROUND_ENEMY_ATTACK_HIT_FRAME 2
#define GROUND_ENEMY_GRAVITY 1
#define GROUND_ENEMY_MAX_FALL_SPEED 6

typedef struct
{
    EnemyType type;
    const char *tim_path;
    uint8_t sheet_u;
    int16_t walk_speed;
    uint8_t attack_range;
    uint8_t hp;
    uint16_t damage;
    uint16_t exp;
    uint8_t walk_anim_speed;
    uint8_t attack_anim_speed;
    uint8_t attack_cooldown;
} GroundEnemyConfig;

static const GroundEnemyConfig s_ground_enemy_configs[] = {
    {
        ENEMY_BLOODY_ZOMBIE, "\\BLDZOMB.TIM", 0,
        1, 28, 2, 6, 12, 8, 6, 30
    },
    {
        ENEMY_SKELETON, "\\SKELETON.TIM", 128,
        1, 28, 2, 6, 12, 8, 6, 30
    }
};

#define GROUND_ENEMY_COUNT \
    (sizeof(s_ground_enemy_configs) / sizeof(s_ground_enemy_configs[0]))

static CD_TEXTURE s_ground_enemy_tims[GROUND_ENEMY_COUNT];
static uint8_t s_ground_enemy_tim_loaded[GROUND_ENEMY_COUNT];

static int16_t ground_enemy_config_index(EnemyType type)
{
    for (uint16_t i = 0; i < GROUND_ENEMY_COUNT; i++)
    {
        if (s_ground_enemy_configs[i].type == type)
            return (int16_t)i;
    }

    return -1;
}

static int32_t ground_enemy_abs(int32_t value)
{
    return value < 0 ? -value : value;
}

static void ground_enemy_animate_walk(Enemy *enemy, const GroundEnemyConfig *config)
{
    enemy->anim.anim_timer++;

    if (enemy->anim.anim_timer >= config->walk_anim_speed)
    {
        enemy->anim.anim_timer = 0;
        enemy->anim.current_frame =
            (uint8_t)((enemy->anim.current_frame + 1) % GROUND_ENEMY_FRAMES);
    }
}

static void ground_enemy_animate_attack(Enemy *enemy, const GroundEnemyConfig *config)
{
    enemy->anim.anim_timer++;

    if (enemy->anim.anim_timer < config->attack_anim_speed)
        return;

    enemy->anim.anim_timer = 0;
    enemy->anim.current_frame++;

    if (enemy->anim.current_frame >= GROUND_ENEMY_FRAMES)
    {
        enemy->state = GROUND_ENEMY_STATE_WALKING;
        enemy->attack_cooldown_timer = config->attack_cooldown;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_timer = 0;
    }
}

void ground_enemy_init(void)
{
    for (uint16_t i = 0; i < GROUND_ENEMY_COUNT; i++)
    {
        int result = cd_load_image(
            s_ground_enemy_configs[i].tim_path,
            &s_ground_enemy_tims[i]);

        if (result == 0)
        {
            s_ground_enemy_tim_loaded[i] = 1;
        }
        else
        {
            s_ground_enemy_tim_loaded[i] = 0;
            printf("Error cargando %s (codigo %d)\n",
                   s_ground_enemy_configs[i].tim_path, result);
        }
    }
}

uint8_t ground_enemy_supports_type(EnemyType type)
{
    return ground_enemy_config_index(type) >= 0;
}

void ground_enemy_setup(Enemy *enemy, EnemyType type, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    int16_t index = ground_enemy_config_index(type);
    if (index < 0)
    {
        enemy->active = 0;
        return;
    }

    const GroundEnemyConfig *config = &s_ground_enemy_configs[index];

    enemy->type = type;
    enemy->active = 1;
    enemy->state = GROUND_ENEMY_STATE_WALKING;
    enemy->x = x;
    enemy->y = y;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->direction = 0;

    enemy->hp = config->hp;
    enemy->max_hp = config->hp;
    enemy->damage = config->damage;
    enemy->exp = config->exp;
    enemy->invulnerable_timer = 0;
    enemy->attack_cooldown_timer = 0;
    enemy->respawn_timer = 0;
    enemy->hit_this_attack = 0;

    enemy->col_w = GROUND_ENEMY_FRAME_W;
    enemy->col_h = GROUND_ENEMY_FRAME_H;

    enemy->anim.w = GROUND_ENEMY_FRAME_W;
    enemy->anim.h = GROUND_ENEMY_FRAME_H;
    enemy->anim.u = config->sheet_u;
    enemy->anim.v = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = GROUND_ENEMY_FRAMES;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = config->walk_anim_speed;
    enemy->anim.anim_dir = 1;
}

void ground_enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y)
{
    if (!enemy || !enemy->active)
        return;

    int16_t index = ground_enemy_config_index(enemy->type);
    if (index < 0)
        return;

    const GroundEnemyConfig *config = &s_ground_enemy_configs[index];

    if (enemy->attack_cooldown_timer > 0)
        enemy->attack_cooldown_timer--;

    int32_t dx = many_x + 8 - (enemy->x + GROUND_ENEMY_FRAME_W / 2);
    int32_t dy = ground_enemy_abs(many_y - enemy->y);

    if (enemy->state == GROUND_ENEMY_STATE_ATTACKING)
    {
        enemy->velocity_x = 0;
        ground_enemy_animate_attack(enemy, config);
    }
    else if (enemy->attack_cooldown_timer == 0 &&
             ground_enemy_abs(dx) <= config->attack_range &&
             dy <= GROUND_ENEMY_FRAME_H / 2)
    {
        enemy->state = GROUND_ENEMY_STATE_ATTACKING;
        enemy->direction = dx >= 0 ? 1 : 0;
        enemy->velocity_x = 0;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_timer = 0;
        enemy->anim.anim_speed = config->attack_anim_speed;
    }
    else
    {
        enemy->state = GROUND_ENEMY_STATE_WALKING;
        enemy->direction = dx >= 0 ? 1 : 0;
        enemy->velocity_x = enemy->direction
            ? config->walk_speed
            : -config->walk_speed;

        enemy->anim.anim_speed = config->walk_anim_speed;
        ground_enemy_animate_walk(enemy, config);
    }

    if (enemy->velocity_y < GROUND_ENEMY_MAX_FALL_SPEED)
        enemy->velocity_y += GROUND_ENEMY_GRAVITY;

    int32_t x = enemy->x;
    int32_t y = enemy->y;
    int32_t vx = enemy->velocity_x;
    int32_t vy = enemy->velocity_y;
    bool grounded = false;

    DynamicLevel *level = level_manager_get_current_level();

    if (level)
    {
        level_resolve_entity_collision(
            level, &x, &y, &vx, &vy,
            GROUND_ENEMY_FRAME_W, GROUND_ENEMY_FRAME_H,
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

    (void)grounded;
}

uint8_t ground_enemy_is_attack_frame(const Enemy *enemy)
{
    return enemy &&
           enemy->active &&
           enemy->state == GROUND_ENEMY_STATE_ATTACKING &&
           enemy->anim.current_frame == GROUND_ENEMY_ATTACK_HIT_FRAME;
}

void ground_enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active)
        return;

    int16_t index = ground_enemy_config_index(enemy->type);
    if (index < 0 || !s_ground_enemy_tim_loaded[index])
        return;

    const GroundEnemyConfig *config = &s_ground_enemy_configs[index];

    int32_t screen_x = enemy->x - cam_x;
    int32_t screen_y = enemy->y - cam_y;

    if (screen_x >= SCREEN_XRES ||
        screen_x + GROUND_ENEMY_FRAME_W <= 0 ||
        screen_y >= SCREEN_YRES ||
        screen_y + GROUND_ENEMY_FRAME_H <= 0)
        return;

    uint8_t r = 128;
    uint8_t g = 128;
    uint8_t b = 128;

    if (enemy->invulnerable_timer > 0 && (enemy->invulnerable_timer & 2))
    {
        r = 255;
        g = 64;
        b = 64;
    }

    uint8_t u = (uint8_t)(
        config->sheet_u + enemy->anim.current_frame * GROUND_ENEMY_FRAME_W);
    uint8_t v = enemy->state == GROUND_ENEMY_STATE_ATTACKING ? 64 : 0;

    render_poly_ft4(
        s_ground_enemy_tims[index],
        screen_x, screen_y,
        GROUND_ENEMY_FRAME_W, GROUND_ENEMY_FRAME_H,
        u, v, r, g, b,
        enemy->direction, 0);
}