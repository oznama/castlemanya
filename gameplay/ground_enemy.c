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
#define GROUND_ENEMY_GRAVITY 1
#define GROUND_ENEMY_MAX_FALL_SPEED 6
#define GROUND_ENEMY_MAX_TARGET_HEIGHT 64
#define GROUND_ENEMY_VERTICAL_ALIGNMENT_TOLERANCE 16

// Proyectiles
#define GROUND_ENEMY_PROJECTILE_GRAVITY (1 << 7) /* 0.5 px/frame^2 */
#define GROUND_ENEMY_PROJECTILE_SPEED_X (3 << GROUND_ENEMY_FP_SHIFT)
#define GROUND_ENEMY_PROJECTILE_SPEED_Y (4 << GROUND_ENEMY_FP_SHIFT)

typedef struct
{
    EnemyType type;
    const char *tim_path;
    uint8_t sheet_u;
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
    uint8_t sheet_faces_right;
} GroundEnemyConfig;

static const GroundEnemyConfig s_ground_enemy_configs[] = {
    {
        .type = ENEMY_SKELETON,
        .tim_path = "\\ASSETS\\IMG\\ENEMIES\\SKELETON.TIM",
        .sheet_u = 0,
        .walk_speed = 1,
        .vision_range = 100,
        .patrol_range = 64,
        .hp = 11,
        .damage = 2,
        .exp = 10,
        .walk_anim_speed = 16,
        .attack_anim_speed = 12,
        .attack_cooldown = 45, /* ~0.75 s de descanso tras cada ataque */
        .walk_frame_count = 3,
        .attack_first_frame = 3,
        .attack_frame_count = 3,
        .attack_hit_frame = 5,
        .level = 3,
        .weapon_u = 192,
        .weapon_v = 0,
        .weapon_w = 16,
        .weapon_h = 8,
        .sheet_faces_right = 1
    },
    {
        .type = ENEMY_SKELETON_SOLDIER,
        .tim_path = "\\ASSETS\\IMG\\ENEMIES\\SKTSLD.TIM",
        .sheet_u = 0,
        .walk_speed = 1,
        .vision_range = 32,
        .patrol_range = 64,
        .hp = 12,
        .damage = 4,
        .exp = 15,
        .walk_anim_speed = 18,
        .attack_anim_speed = 16,
        .attack_cooldown = 36, /* ~0.6 s de descanso tras cada ataque */
        .walk_frame_count = 3,
        .attack_first_frame = 3,
        .attack_frame_count = 3,
        .attack_hit_frame = 5,
        .level = 4,
        .weapon_u = 192,
        .weapon_v = 0,
        .weapon_w = GROUND_ENEMY_WEAPON_W,
        .weapon_h = GROUND_ENEMY_WEAPON_H,
        .sheet_faces_right = 1
    }
};

#define GROUND_ENEMY_COUNT (sizeof(s_ground_enemy_configs) / sizeof(s_ground_enemy_configs[0]))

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
        enemy->attack_cooldown_timer = config->attack_cooldown;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_timer = 0;
        enemy->weapon_fired = 0;
    }
}

uint8_t ground_enemy_init(void)
{
    uint8_t all_loaded = 1;

    for (uint16_t i = 0; i < GROUND_ENEMY_COUNT; i++)
    {
        if (s_ground_enemy_tim_loaded[i])
            continue;

        int result = cd_load_image(
            s_ground_enemy_configs[i].tim_path,
            &s_ground_enemy_tims[i]);

        if (result == 0)
        {
            s_ground_enemy_tim_loaded[i] = 1;
        }
        else
        {
            all_loaded = 0;
            printf("Error cargando %s (codigo %d)\n",
                   s_ground_enemy_configs[i].tim_path, result);
        }
    }

    return all_loaded;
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
    switch (type)
    {
    case ENEMY_SKELETON_SOLDIER:
        enemy->weaponType = WEAPON_TYPE_ATTACHED;
        enemy->weapon_offset = 16;
        break;
    case ENEMY_SKELETON:
        enemy->weaponType = WEAPON_TYPE_PROJECTILE;
        enemy->weapon_offset = 16;
        break;
    default:
        break;
    }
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
    enemy->respawn_timer = 0;
    enemy->hit_this_attack = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;

    enemy->col_w = GROUND_ENEMY_FRAME_W;
    enemy->col_h = GROUND_ENEMY_FRAME_H;

    enemy->anim.w = GROUND_ENEMY_FRAME_W;
    enemy->anim.h = GROUND_ENEMY_FRAME_H;
    enemy->anim.u = config->sheet_u;
    enemy->anim.v = 0;
    enemy->anim.current_frame = 0;
    enemy->anim.total_frames = config->attack_first_frame + config->attack_frame_count;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_speed = config->walk_anim_speed;
    enemy->anim.anim_dir = 1;

    if (enemy->weaponType == WEAPON_TYPE_PROJECTILE) {
        enemy->weapon_fired = 0;
        enemy->projectile_active = 0;
        enemy->projectile_x_fp = 0;
        enemy->projectile_y_fp = 0;
        enemy->projectile_vx_fp = 0;
        enemy->projectile_vy_fp = 0;
    }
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
    }

    int32_t dx = many_x + 8 - (enemy->x + GROUND_ENEMY_FRAME_W / 2);
    int32_t vertical_delta = enemy->y - many_y;
    uint8_t many_in_vertical_range = vertical_delta >= -GROUND_ENEMY_VERTICAL_ALIGNMENT_TOLERANCE && vertical_delta <= GROUND_ENEMY_MAX_TARGET_HEIGHT;
    uint8_t many_in_sight = ground_enemy_abs(dx) <= config->vision_range && many_in_vertical_range;

    DynamicLevel *level = level_manager_get_current_level();

    if (enemy->state == GROUND_ENEMY_STATE_ATTACKING)
    {
        enemy->velocity_x = 0;
        ground_enemy_animate_attack(enemy, config);
    }
    else if (many_in_sight && enemy->attack_cooldown_timer == 0)
    {
        enemy->state = GROUND_ENEMY_STATE_ATTACKING;
        enemy->direction = dx >= 0 ? 1 : 0;
        enemy->velocity_x = 0;
        enemy->anim.current_frame = config->attack_first_frame;
        enemy->anim.anim_timer = 0;
        enemy->anim.anim_speed = config->attack_anim_speed;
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
            int32_t level_right = (int32_t)level->pixel_width - GROUND_ENEMY_FRAME_W;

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
            GROUND_ENEMY_FRAME_W, GROUND_ENEMY_FRAME_H,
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
    uint8_t v = 0;
    uint8_t flip_u = enemy->direction != config->sheet_faces_right;

    // Si esta atacando, se encuentra en el frame de daño y tiene arma dibuja el arma
    if (enemy->state == GROUND_ENEMY_STATE_ATTACKING  // Si esta atacando
        && enemy->anim.current_frame == config->attack_hit_frame // Si se encuentra en el frame de daño
        && enemy->weaponType // Si tiene arma
    ) {

        if ( enemy-> weaponType == WEAPON_TYPE_ATTACHED ) {
            int32_t hand_x = screen_x + (enemy->direction ? (enemy->weapon_offset - 1) : 0);
            // Si el arma es de tipo WEAPON_TYPE_ATTACHED se incrementa su valor en weapon_offset x 2 pra que se alinie a la mano
            int32_t hand_y = enemy->weaponType == WEAPON_TYPE_ATTACHED ? screen_y + (enemy->weapon_offset * 2) : screen_y;
            int32_t weapon_x = enemy->direction ? hand_x + GROUND_ENEMY_FRAME_W / 2 : hand_x - enemy->weapon_offset;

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
            enemy->projectile_u = config->weapon_u;
            enemy->projectile_v = config->weapon_v;

            if (!enemy->projectile_active)
            {
                enemy->projectile_active = 1;
                enemy->projectile_x_fp = enemy->x << GROUND_ENEMY_FP_SHIFT;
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
            (enemy->projectile_x_fp >> GROUND_ENEMY_FP_SHIFT) - cam_x + (enemy->direction ? GROUND_ENEMY_FRAME_W / 2 : 0);
        int32_t projectile_y =
            (enemy->projectile_y_fp >> GROUND_ENEMY_FP_SHIFT) - cam_y;

        render_poly_ft4_z(
            s_ground_enemy_tims[index],
            projectile_x, projectile_y,
            config->weapon_w, config->weapon_h,
            (uint8_t)enemy->projectile_u,
            (uint8_t)enemy->projectile_v,
            r, g, b, flip_u, 0, Z_ENEMY);
    }

    render_poly_ft4_z(
        s_ground_enemy_tims[index],
        screen_x, screen_y,
        GROUND_ENEMY_FRAME_W, GROUND_ENEMY_FRAME_H,
        u, v, r, g, b,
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
        enemy->weaponType != WEAPON_TYPE_ATTACHED ||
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

    int32_t hand_x =
        enemy->x + (enemy->direction ? enemy->weapon_offset - 1 : 0);

    int32_t weapon_x = enemy->direction
        ? hand_x + GROUND_ENEMY_FRAME_W / 2
        : hand_x - enemy->weapon_offset;

    int32_t weapon_y = enemy->y + enemy->weapon_offset * 2;

    if (out_x) *out_x = weapon_x;
    if (out_y) *out_y = weapon_y;
    if (out_w) *out_w = config->weapon_w;
    if (out_h) *out_h = config->weapon_h;

    return 1;
}