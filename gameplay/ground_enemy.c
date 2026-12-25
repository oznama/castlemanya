#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#include "ground_enemy.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../helpers/level/level_generator.h"
#include "../helpers/level/level_manager.h"

#define GROUND_ENEMY_GRAVITY 1
#define GROUND_ENEMY_MAX_FALL_SPEED 6
#define GROUND_ENEMY_MAX_TARGET_HEIGHT 64
#define GROUND_ENEMY_VERTICAL_ALIGNMENT_TOLERANCE 16
#define GROUND_ENEMY_POSITION_STEP_FRAMES 8
#define GROUND_ENEMY_POSITION_PAUSE_FRAMES 4

// Proyectiles
#define GROUND_ENEMY_PROJECTILE_GRAVITY (1 << 7) /* 0.5 px/frame^2 */
#define GROUND_ENEMY_PROJECTILE_SPEED_X (3 << GROUND_ENEMY_FP_SHIFT)
#define GROUND_ENEMY_PROJECTILE_SPEED_Y (4 << GROUND_ENEMY_FP_SHIFT)
#define GROUND_ENEMY_PROJECTILE_ANIM_SPEED 6

typedef struct
{
    uint8_t u;
    uint8_t v;
    uint8_t w;
    uint8_t h;
    int8_t offset_x;
} GroundEnemyFrame;

typedef struct
{
    EnemyType type;
    const char *tim_path;
    const GroundEnemyFrame *frames;
    const GroundEnemyFrame *projectile_frames;
    EnemyWeaponType weapon_type;
    uint8_t body_w;
    uint8_t body_h;
    uint8_t distance_control;
    uint8_t preferred_min_distance;
    uint8_t preferred_max_distance;
    uint8_t attack_windup_frames;
    uint8_t melee_lunge_speed;
    int16_t walk_speed;
    uint16_t vision_range;
    uint16_t patrol_range;
    uint8_t hp;
    uint16_t damage;
    uint16_t exp;
    uint8_t walk_anim_speed;
    uint8_t attack_anim_speed;
    uint8_t attack_cooldown;
    uint8_t walk_frame_count;
    uint8_t attack_first_frame;
    uint8_t attack_frame_count;
    uint8_t attack_hit_frame;
    uint8_t level;
    uint8_t weapon_u;
    uint8_t weapon_v;
    uint8_t weapon_w;
    uint8_t weapon_h;
    uint8_t projectile_frame_count;
    uint8_t projectile_anim_speed;
    uint8_t weapon_embedded;
    uint8_t attack_hitbox_x;
    uint8_t attack_hitbox_y;
    uint8_t attack_hitbox_w;
    uint8_t attack_hitbox_h;
    uint8_t sheet_faces_right;
} GroundEnemyConfig;

static const GroundEnemyFrame s_skeleton_frames[] = {
    { 0, 0, 32, 64, 0 },
    { 32, 0, 32, 64, 0 },
    { 64, 0, 32, 64, 0 },
    { 96, 0, 32, 64, 0 },
    { 0, 64, 32, 64, 0 },
    { 32, 64, 32, 64, 0 },
    { 64, 64, 32, 64, 0 },
    { 96, 64, 32, 64, 0 }
};

static const GroundEnemyFrame s_skeleton_projectile_frames[] = {
    { 0, 128, 16, 16, 0 },
    { 16, 128, 16, 16, 0 },
    { 32, 128, 16, 16, 0 },
    { 48, 128, 16, 16, 0 }
};

static const GroundEnemyFrame s_bloody_zombie_frames[] = {
    /* Ground-contact anchor: leftmost visible foot pixel, referenced at x=5. */
    { 0, 0, 32, 64, 0 },
    { 32, 0, 32, 64, 0 },
    { 64, 0, 32, 64, 0 },
    { 96, 0, 32, 64, 2 },
    { 128, 0, 32, 64, -2 },
    { 0, 64, 48, 64, -10 },
    { 48, 64, 48, 64, -16 },
    { 96, 64, 48, 64, -1 }
};

static const GroundEnemyFrame s_axe_lord_frames[] = {
    { 0, 0, 32, 64, 0 },
    { 32, 0, 32, 64, 1 },
    { 64, 0, 32, 64, 2 },
    { 96, 0, 48, 64, -2 },
    { 0, 80, 32, 64, -2 },
    { 32, 64, 32, 80, -2 },
    { 64, 64, 48, 80, 0 },
    { 112, 64, 64, 80, -7 }
};

static const GroundEnemyFrame s_soldier_lance_frames[] = {
    { 0, 0, 64, 48, 0 },
    { 64, 0, 64, 48, -5 },
    { 0, 48, 80, 48, -6 },
    { 80, 48, 80, 48, 2 }
};

static const GroundEnemyConfig s_ground_enemy_configs[] = {
    {
        .type = ENEMY_SKELETON,
        .tim_path = "\\ASSETS\\IMG\\ENEMIES\\SKELETON.TIM",
        .frames = s_skeleton_frames,
        .projectile_frames = s_skeleton_projectile_frames,
        .weapon_type = WEAPON_TYPE_PROJECTILE,
        .body_w = 32,
        .body_h = 48,
        .distance_control = 1,
        .preferred_min_distance = 56,
        .preferred_max_distance = 88,
        .attack_windup_frames = 10,
        .walk_speed = 1,
        .vision_range = 128,
        .patrol_range = 64,
        .hp = 10,
        .damage = 2,
        .exp = 15,
        .walk_anim_speed = 16,
        .attack_anim_speed = 12,
        .attack_cooldown = 45, /* ~0.75 s de descanso tras cada ataque */
        .walk_frame_count = 4,
        .attack_first_frame = 4,
        .attack_frame_count = 4,
        .attack_hit_frame = 7,
        .level = 3,
        .weapon_u = 48,
        .weapon_v = 0,
        .weapon_w = 16,
        .weapon_h = 16,
        .projectile_frame_count = 4,
        .projectile_anim_speed = GROUND_ENEMY_PROJECTILE_ANIM_SPEED,
        .weapon_embedded = 0,
        .sheet_faces_right = 1
    },
    {
        .type = ENEMY_BLOODY_ZOMBIE,
        .tim_path = "\\ASSETS\\IMG\\ENEMIES\\BLDZMB.TIM",
        .frames = s_bloody_zombie_frames,
        .weapon_type = WEAPON_TYPE_NONE,
        .body_w = 32,
        .body_h = 64,
        .distance_control = 0,
        .attack_windup_frames = 8,
        .melee_lunge_speed = 2,
        .walk_speed = 1,
        .vision_range = 128,
        .patrol_range = 64,
        .hp = 10,
        .damage = 4,
        .exp = 15,
        .walk_anim_speed = 18,
        .attack_anim_speed = 16,
        .attack_cooldown = 36, /* ~0.6 s de descanso tras cada ataque */
        .walk_frame_count = 4,
        .attack_first_frame = 4,
        .attack_frame_count = 4,
        .attack_hit_frame = 7,
        .level = 4,
        .weapon_embedded = 1,
        .attack_hitbox_x = 32,
        .attack_hitbox_y = 30,
        .attack_hitbox_w = 16,
        .attack_hitbox_h = 4,
        .sheet_faces_right = 1
    },
    {
        .type = ENEMY_AXE_LORD_BLUE,
        .tim_path = "\\ASSETS\\IMG\\ENEMIES\\AXELORD.TIM",
        .frames = s_axe_lord_frames,
        .weapon_type = WEAPON_TYPE_NONE,
        .body_w = 32,
        .body_h = 48,
        .distance_control = 1,
        .preferred_min_distance = 24,
        .preferred_max_distance = 40,
        .attack_windup_frames = 10,
        .melee_lunge_speed = 3,
        .walk_speed = 1,
        .vision_range = 192,
        .patrol_range = 64,
        .hp = 30,
        .damage = 4,
        .exp = 20,
        .walk_anim_speed = 18,
        .attack_anim_speed = 16,
        .attack_cooldown = 36,
        .walk_frame_count = 4,
        .attack_first_frame = 4,
        .attack_frame_count = 4,
        .attack_hit_frame = 7,
        .level = 4,
        .weapon_embedded = 1,
        .attack_hitbox_x = 53,
        .attack_hitbox_y = 58,
        .attack_hitbox_w = 9,
        .attack_hitbox_h = 20,
        .sheet_faces_right = 1
    },
    {
        .type = ENEMY_SOLDIER_LANCE,
        .tim_path = "\\ASSETS\\IMG\\ENEMIES\\SLDLANCE.TIM",
        .frames = s_soldier_lance_frames,
        .weapon_type = WEAPON_TYPE_NONE,
        .body_w = 64,
        .body_h = 48,
        .distance_control = 1,
        .preferred_min_distance = 40,
        .preferred_max_distance = 64,
        .attack_windup_frames = 12,
        .melee_lunge_speed = 3,
        .walk_speed = 1,
        .vision_range = 192,
        .patrol_range = 64,
        .hp = 30,
        .damage = 4,
        .exp = 20,
        .walk_anim_speed = 20,
        .attack_anim_speed = 18,
        .attack_cooldown = 36,
        .walk_frame_count = 2,
        .attack_first_frame = 2,
        .attack_frame_count = 2,
        .attack_hit_frame = 3,
        .level = 4,
        .weapon_embedded = 1,
        .attack_hitbox_x = 64,
        .attack_hitbox_y = 22,
        .attack_hitbox_w = 16,
        .attack_hitbox_h = 3,
        .sheet_faces_right = 1
    }
};

#define GROUND_ENEMY_COUNT (sizeof(s_ground_enemy_configs) / sizeof(s_ground_enemy_configs[0]))

static CD_TEXTURE s_ground_enemy_tims[GROUND_ENEMY_COUNT];
static uint8_t s_ground_enemy_tim_loaded[GROUND_ENEMY_COUNT];

void ground_enemy_invalidate_texture_cache(void)
{
    for (uint16_t i = 0; i < GROUND_ENEMY_COUNT; i++)
        s_ground_enemy_tim_loaded[i] = 0;
}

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
        uint8_t next_frame = enemy->anim.current_frame + 1;
        if (next_frame >= config->walk_frame_count)
            next_frame = 0;
        enemy->anim.current_frame = next_frame;
    }
}

static void ground_enemy_animate_attack(Enemy *enemy, const GroundEnemyConfig *config)
{
    enemy->anim.anim_timer++;

    if (enemy->anim.anim_timer < config->attack_anim_speed)
        return;

    enemy->anim.anim_timer = 0;
    enemy->anim.current_frame++;

    if (enemy->anim.current_frame >= config->attack_first_frame + config->attack_frame_count)
    {
        enemy->state = GROUND_ENEMY_STATE_WALKING;
        enemy->combat_state = GROUND_ENEMY_COMBAT_POSITIONING;
        enemy->attack_cooldown_timer = config->attack_cooldown;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_timer = 0;
        enemy->attack_timer = 0;
        enemy->weapon_fired = 0;
    }
}

static void ground_enemy_begin_attack(
    Enemy *enemy,
    const GroundEnemyConfig *config,
    int32_t dx)
{
    enemy->state = GROUND_ENEMY_STATE_ATTACKING;
    enemy->direction = dx >= 0 ? 1 : 0;
    enemy->velocity_x = 0;
    enemy->attack_timer = 0;
    enemy->anim.anim_timer = 0;

    if (config->distance_control)
    {
        enemy->combat_state = GROUND_ENEMY_COMBAT_POSITIONING;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_speed = config->walk_anim_speed;
    }
    else if (config->weapon_type == WEAPON_TYPE_ATTACHED && config->melee_lunge_speed > 0)
    {
        enemy->combat_state = GROUND_ENEMY_COMBAT_WINDUP;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_speed = config->walk_anim_speed;
    }
    else
    {
        enemy->combat_state = GROUND_ENEMY_COMBAT_STRIKE;
        enemy->anim.current_frame = config->attack_first_frame;
        enemy->anim.anim_speed = config->attack_anim_speed;
    }
}

static uint8_t ground_enemy_can_step(
    const Enemy *enemy,
    const DynamicLevel *level,
    int32_t step,
    uint8_t body_w,
    uint8_t body_h)
{
    if (!level)
        return 1;

    int32_t x = enemy->x;
    int32_t y = enemy->y;
    int32_t vx = step;
    int32_t vy = 1;
    bool grounded = false;

    level_resolve_entity_collision(
        level,
        &x,
        &y,
        &vx,
        &vy,
        body_w,
        body_h,
        -1,
        &grounded);

    return grounded && vx != 0;
}

static void ground_enemy_update_attack(
    Enemy *enemy,
    const GroundEnemyConfig *config,
    int32_t dx,
    const DynamicLevel *level)
{
    int32_t distance = ground_enemy_abs(dx);

    if (enemy->combat_state == GROUND_ENEMY_COMBAT_STRIKE)
    {
        enemy->combat_state = GROUND_ENEMY_COMBAT_STRIKE;

        if (config->weapon_type == WEAPON_TYPE_PROJECTILE ||
            enemy->attack_timer >= GROUND_ENEMY_POSITION_STEP_FRAMES)
        {
            enemy->velocity_x = 0;
        }
        else
        {
            int32_t lunge_speed = enemy->direction
                ? config->melee_lunge_speed
                : -config->melee_lunge_speed;

            if (ground_enemy_can_step(
                    enemy,
                    level,
                    lunge_speed,
                    config->body_w,
                    config->body_h))
            {
                enemy->velocity_x = (int16_t)lunge_speed;
            }
            else
            {
                enemy->velocity_x = 0;
            }
        }

        enemy->attack_timer++;
        ground_enemy_animate_attack(enemy, config);
        return;
    }

    enemy->direction = dx >= 0 ? 1 : 0;
    if (enemy->combat_state == GROUND_ENEMY_COMBAT_WINDUP)
    {
        enemy->velocity_x = 0;
        enemy->attack_timer++;

        if (enemy->attack_timer >= config->attack_windup_frames)
        {
            enemy->combat_state = GROUND_ENEMY_COMBAT_STRIKE;
            enemy->attack_timer = 0;
            enemy->anim.current_frame =
                config->attack_first_frame;
            enemy->anim.anim_timer = 0;
            enemy->anim.anim_speed =
                config->attack_anim_speed;
        }
        return;
    }

    int8_t position_direction = 0;
    if (distance < config->preferred_min_distance)
        position_direction = enemy->direction ? -1 : 1;
    else if (distance > config->preferred_max_distance)
        position_direction = enemy->direction ? 1 : -1;

    if (position_direction == 0)
    {
        enemy->combat_state = GROUND_ENEMY_COMBAT_WINDUP;
        enemy->velocity_x = 0;
        enemy->attack_timer = 0;
        enemy->anim.anim_timer = 0;
        enemy->anim.current_frame = 0;
        return;
    }

    uint16_t step_cycle =
        GROUND_ENEMY_POSITION_STEP_FRAMES +
        GROUND_ENEMY_POSITION_PAUSE_FRAMES;

    if ((enemy->attack_timer % step_cycle) <
        GROUND_ENEMY_POSITION_STEP_FRAMES)
    {
        int32_t step =
            position_direction * config->walk_speed;

        if (ground_enemy_can_step(
                enemy,
                level,
                step,
                config->body_w,
                config->body_h))
        {
            enemy->velocity_x = (int16_t)step;
            ground_enemy_animate_walk(enemy, config);
        }
        else
        {
            enemy->combat_state =
                GROUND_ENEMY_COMBAT_WINDUP;
            enemy->velocity_x = 0;
            enemy->attack_timer = 0;
        }
    }
    else
    {
        enemy->velocity_x = 0;
    }

    enemy->attack_timer++;
}

uint8_t ground_enemy_init(EnemyType type)
{
    int16_t index = ground_enemy_config_index(type);
    if (index < 0)
        return 0;

    if (s_ground_enemy_tim_loaded[index])
        return 1;

    int result = cd_load_image(
        s_ground_enemy_configs[index].tim_path,
        &s_ground_enemy_tims[index]);

    if (result == 0)
    {
        s_ground_enemy_tim_loaded[index] = 1;
        return 1;
    }

    printf("Error cargando %s (codigo %d)\n",
           s_ground_enemy_configs[index].tim_path, result);
    return 0;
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
    enemy->weaponType = config->weapon_type;
    enemy->weapon_offset = 16;
    enemy->active = 1;
    enemy->state = GROUND_ENEMY_STATE_WALKING;
    enemy->x = x;
    enemy->y = y;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->velocity_x = 0;
    enemy->velocity_y = 0;
    enemy->direction = config->sheet_faces_right;

    enemy->hp = config->hp;
    enemy->max_hp = config->hp;
    enemy->damage = config->damage;
    enemy->exp = config->exp;
    enemy->level = config->level;
    enemy->invulnerable_timer = 0;
    enemy->attack_cooldown_timer = 0;
    enemy->combat_state = GROUND_ENEMY_COMBAT_POSITIONING;
    enemy->attack_timer = 0;
    enemy->respawn_timer = 0;
    enemy->hit_this_attack = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;

    enemy->col_w = config->body_w;
    enemy->col_h = config->body_h;

    enemy->anim.w = config->body_w;
    enemy->anim.h = config->body_h;
    enemy->anim.u = config->frames[0].u;
    enemy->anim.v = config->frames[0].v;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = config->attack_first_frame + config->attack_frame_count;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = config->walk_anim_speed;
    enemy->anim.anim_dir = 1;

    enemy->weapon_fired = 0;
    enemy->projectile_active = 0;
    enemy->projectile_u = 0;
    enemy->projectile_v = 0;
    enemy->projectile_x_fp = 0;
    enemy->projectile_y_fp = 0;
    enemy->projectile_vx_fp = 0;
    enemy->projectile_vy_fp = 0;
}

void ground_enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y)
{
    if (!enemy || !enemy->active)
        return;

    int16_t index = ground_enemy_config_index(enemy->type);
    if (index < 0)
        return;

    const GroundEnemyConfig *config = &s_ground_enemy_configs[index];

    if (enemy->projectile_active)
    {
        enemy->projectile_x_fp += enemy->projectile_vx_fp;
        enemy->projectile_y_fp += enemy->projectile_vy_fp;
        enemy->projectile_vy_fp += GROUND_ENEMY_PROJECTILE_GRAVITY;

        if (config->projectile_frames &&
            enemy->projectile_u + 1 < config->projectile_frame_count)
        {
            enemy->projectile_v++;
            if (enemy->projectile_v >= config->projectile_anim_speed)
            {
                enemy->projectile_v = 0;
                enemy->projectile_u++;
            }
        }
    }

    int32_t dx =
        many_x + 8 - (enemy->x + config->body_w / 2);
    int32_t vertical_delta = enemy->y - many_y;
    uint8_t many_in_vertical_range = vertical_delta >= -GROUND_ENEMY_VERTICAL_ALIGNMENT_TOLERANCE && vertical_delta <= GROUND_ENEMY_MAX_TARGET_HEIGHT;
    uint8_t many_in_sight = ground_enemy_abs(dx) <= config->vision_range && many_in_vertical_range;

    DynamicLevel *level = level_manager_get_current_level();

    if (enemy->state == GROUND_ENEMY_STATE_ATTACKING)
    {
        ground_enemy_update_attack(
            enemy,
            config,
            dx,
            level);
    }
    else if (many_in_sight && enemy->attack_cooldown_timer == 0)
    {
        ground_enemy_begin_attack(enemy, config, dx);
    }
    else
    {
        enemy->state = GROUND_ENEMY_STATE_WALKING;

        if (enemy->attack_cooldown_timer > 0)
            enemy->attack_cooldown_timer--;

        int32_t patrol_left = enemy->initial_x - config->patrol_range;
        int32_t patrol_right = enemy->initial_x + config->patrol_range;

        if (patrol_left < 0)
            patrol_left = 0;

        if (level)
        {
            int32_t level_right =
                (int32_t)level->pixel_width - config->body_w;

            if (patrol_right > level_right)
                patrol_right = level_right;
        }

        if (patrol_right < patrol_left)
            patrol_right = patrol_left;

        /* Al alcanzar cualquiera de los extremos, invertir el sentido. */
        if (enemy->direction && enemy->x >= patrol_right)
            enemy->direction = 0;
        else if (!enemy->direction && enemy->x <= patrol_left)
            enemy->direction = 1;

        enemy->velocity_x = enemy->direction ? config->walk_speed : -config->walk_speed;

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

    if (level)
    {
        level_resolve_entity_collision(
            level, &x, &y, &vx, &vy,
            config->body_w, config->body_h,
            -1, &grounded);
    }
    else
    {
        x += vx;
        y += vy;
    }

    if (enemy->velocity_x != 0 && vx == 0) enemy->direction = enemy->velocity_x > 0 ? 0 : 1;

    enemy->x = x;
    enemy->y = y;
    enemy->velocity_x = (int16_t)vx;
    enemy->velocity_y = (int16_t)vy;

    (void)grounded;
}

uint8_t ground_enemy_is_attack_frame(const Enemy *enemy)
{
    if (!enemy || !enemy->active ||
        enemy->state != GROUND_ENEMY_STATE_ATTACKING)
        return 0;

    int16_t index = ground_enemy_config_index(enemy->type);
    if (index < 0)
        return 0;

    return enemy->anim.current_frame == s_ground_enemy_configs[index].attack_hit_frame;
}

void ground_enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active)
        return;

    int16_t index = ground_enemy_config_index(enemy->type);
    if (index < 0 || !s_ground_enemy_tim_loaded[index])
        return;

    const GroundEnemyConfig *config = &s_ground_enemy_configs[index];
    const GroundEnemyFrame *frame =
        &config->frames[enemy->anim.current_frame];

    int32_t screen_x = enemy->x - cam_x;
    int32_t screen_y = enemy->y - cam_y;
    uint8_t facing_right =
        enemy->direction == config->sheet_faces_right;

    screen_x += facing_right ? frame->offset_x : -frame->offset_x;

    if (!facing_right && frame->w > config->body_w)
        screen_x -= frame->w - config->body_w;

    screen_y += config->body_h - frame->h;

    if (screen_x >= SCREEN_XRES || screen_x + frame->w <= 0 || screen_y >= SCREEN_YRES || screen_y + frame->h <= 0)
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

    uint8_t flip_u = !facing_right;

    // Si esta atacando, se encuentra en el frame de daño y tiene arma dibuja el arma
    if (enemy->state == GROUND_ENEMY_STATE_ATTACKING  // Si esta atacando
        && enemy->anim.current_frame == config->attack_hit_frame // Si se encuentra en el frame de daño
        && enemy->weaponType // Si tiene arma
        && !config->weapon_embedded
    ) {

        if ( enemy-> weaponType == WEAPON_TYPE_ATTACHED ) {
            int32_t hand_x = screen_x + (enemy->direction ? (enemy->weapon_offset - 1) : 0);
            // Si el arma es de tipo WEAPON_TYPE_ATTACHED se incrementa su valor en weapon_offset x 2 pra que se alinie a la mano
            int32_t hand_y = enemy->weaponType == WEAPON_TYPE_ATTACHED ? screen_y + (enemy->weapon_offset * 2) : screen_y;
            int32_t weapon_x = enemy->direction
                ? hand_x + config->body_w / 2
                : hand_x - enemy->weapon_offset;

            // Render del arma
            render_poly_ft4_z(
                s_ground_enemy_tims[index],
                weapon_x, hand_y,
                config->weapon_w, config->weapon_h,
                config->weapon_u, config->weapon_v,
                r, g, b, flip_u, 0, Z_ENEMY);
        } else if (enemy->weaponType == WEAPON_TYPE_PROJECTILE && !enemy->weapon_fired)
        {
            enemy->weapon_fired = 1;
            enemy->projectile_u = 0;
            enemy->projectile_v = 0;

            if (!enemy->projectile_active)
            {
                enemy->projectile_active = 1;
                enemy->projectile_x_fp =
                    (enemy->x + (enemy->direction ? config->body_w / 2 : 0))
                    << GROUND_ENEMY_FP_SHIFT;
                enemy->projectile_y_fp = enemy->y << GROUND_ENEMY_FP_SHIFT;
                enemy->projectile_vx_fp = enemy->direction
                    ? GROUND_ENEMY_PROJECTILE_SPEED_X
                    : -GROUND_ENEMY_PROJECTILE_SPEED_X;
                enemy->projectile_vy_fp = -GROUND_ENEMY_PROJECTILE_SPEED_Y;
            }
        }
    }

    // Dibuja el arma arrojadiza
    if (enemy->weaponType == WEAPON_TYPE_PROJECTILE && enemy->projectile_active)
    {
        int32_t projectile_x =
            (enemy->projectile_x_fp >> GROUND_ENEMY_FP_SHIFT) -
            cam_x;
        int32_t projectile_y =
            (enemy->projectile_y_fp >> GROUND_ENEMY_FP_SHIFT) - cam_y;
        uint8_t projectile_u = config->weapon_u;
        uint8_t projectile_v = config->weapon_v;
        uint8_t projectile_w = config->weapon_w;
        uint8_t projectile_h = config->weapon_h;

        if (config->projectile_frames)
        {
            uint8_t frame_index = (uint8_t)enemy->projectile_u;
            if (frame_index >= config->projectile_frame_count)
                frame_index = config->projectile_frame_count - 1;

            const GroundEnemyFrame *projectile_frame =
                &config->projectile_frames[frame_index];

            projectile_u = projectile_frame->u;
            projectile_v = projectile_frame->v;
            projectile_w = projectile_frame->w;
            projectile_h = projectile_frame->h;
        }

        render_poly_ft4_z(
            s_ground_enemy_tims[index],
            projectile_x, projectile_y,
            projectile_w, projectile_h,
            projectile_u, projectile_v,
            r, g, b,
            enemy->projectile_vx_fp < 0 ? 1 : 0,
            0, Z_ENEMY);
    }

    render_poly_ft4_z(
        s_ground_enemy_tims[index],
        screen_x, screen_y,
        frame->w, frame->h,
        frame->u, frame->v, r, g, b,
        flip_u, 0, Z_ENEMY);
}

uint8_t ground_enemy_get_attached_weapon_hitbox(
    const Enemy *enemy,
    int32_t *out_x,
    int32_t *out_y,
    int32_t *out_w,
    int32_t *out_h)
{
    if (!enemy ||
        !enemy->active ||
        enemy->weapon_offset <= 0 ||
        enemy->state != GROUND_ENEMY_STATE_ATTACKING)
    {
        return 0;
    }

    int16_t index = ground_enemy_config_index(enemy->type);
    if (index < 0)
        return 0;

    const GroundEnemyConfig *config = &s_ground_enemy_configs[index];

    if (enemy->anim.current_frame != config->attack_hit_frame)
        return 0;

    if (config->weapon_embedded)
    {
        const GroundEnemyFrame *frame =
            &config->frames[enemy->anim.current_frame];
        int32_t hitbox_x = config->attack_hitbox_x;
        int32_t hitbox_y = config->attack_hitbox_y;
        int32_t hitbox_w = config->attack_hitbox_w;
        int32_t hitbox_h = config->attack_hitbox_h;

        if (hitbox_w > 0 && hitbox_h > 0)
        {
            int32_t frame_x = enemy->x + (
                enemy->direction == config->sheet_faces_right
                    ? frame->offset_x
                    : -frame->offset_x -
                        (frame->w - config->body_w));

            if (enemy->direction == config->sheet_faces_right)
                hitbox_x = frame_x + hitbox_x;
            else
                hitbox_x =
                    frame_x + frame->w - hitbox_x - hitbox_w;

            if (out_x)
                *out_x = hitbox_x;
            if (out_y)
                *out_y = enemy->y + config->body_h -
                    frame->h + hitbox_y;
            if (out_w)
                *out_w = hitbox_w;
            if (out_h)
                *out_h = hitbox_h;

            return 1;
        }

        if (enemy->weaponType != WEAPON_TYPE_ATTACHED)
            return 0;

        int32_t weapon_w = frame->w - config->body_w;

        if (weapon_w <= 0)
            return 0;

        if (out_x)
        {
            *out_x = enemy->x + (
                enemy->direction == config->sheet_faces_right
                    ? config->body_w
                    : -weapon_w);
        }
        if (out_y)
            *out_y = enemy->y + config->body_h - frame->h;
        if (out_w)
            *out_w = weapon_w;
        if (out_h)
            *out_h = frame->h;

        return 1;
    }

    if (enemy->weaponType != WEAPON_TYPE_ATTACHED)
        return 0;

    int32_t hand_x =
        enemy->x + (enemy->direction ? enemy->weapon_offset - 1 : 0);

    int32_t weapon_x = enemy->direction
        ? hand_x + config->body_w / 2
        : hand_x - enemy->weapon_offset;

    int32_t weapon_y = enemy->y + enemy->weapon_offset * 2;

    if (out_x) *out_x = weapon_x;
    if (out_y) *out_y = weapon_y;
    if (out_w) *out_w = config->weapon_w;
    if (out_h) *out_h = config->weapon_h;

    return 1;
}