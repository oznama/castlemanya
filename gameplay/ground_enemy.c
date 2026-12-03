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
} GroundEnemyConfig;

static const GroundEnemyConfig s_ground_enemy_configs[] = {
    {
        ENEMY_BLOODY_ZOMBIE, "\\BLDZOMB.TIM", 0,
        1, 32, 64, 12, 6, 15, 18, 16, 30
    },
    {
        ENEMY_SKELETON, "\\SKELETON.TIM", 128,
        1, 100, 64, 11, 6, 10, 16, 12, 30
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
        uint8_t next_frame = enemy->anim.current_frame + 1;
        if (next_frame >= GROUND_ENEMY_FRAMES)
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

    if (enemy->anim.current_frame >= GROUND_ENEMY_FRAMES)
    {
        enemy->state = GROUND_ENEMY_STATE_WALKING;
        enemy->attack_cooldown_timer = config->attack_cooldown;
        enemy->anim.current_frame = 0;
        enemy->anim.anim_timer = 0;
        enemy->weapon_fired = 0;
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
    switch (type)
    {
    case ENEMY_BLOODY_ZOMBIE:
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

    if (enemy->attack_cooldown_timer > 0)
        enemy->attack_cooldown_timer--;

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
        enemy->anim.current_frame = 0;
        enemy->anim.anim_timer = 0;
        enemy->anim.anim_speed = config->attack_anim_speed;
    }
    else
    {
        enemy->state = GROUND_ENEMY_STATE_WALKING;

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
    return enemy &&
           enemy->active &&
           enemy->state == GROUND_ENEMY_STATE_ATTACKING &&
           enemy->anim.current_frame >= GROUND_ENEMY_ATTACK_HIT_FRAME && enemy->anim.current_frame < GROUND_ENEMY_FRAMES;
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
    uint8_t v = (enemy->state == GROUND_ENEMY_STATE_ATTACKING) ? 64 : 0;

    // Si esta atacando, se encuentra en el frame de daño y tiene arma dibuja el arma
    if (enemy->state == GROUND_ENEMY_STATE_ATTACKING  // Si esta atacando
        && enemy->anim.current_frame > GROUND_ENEMY_ATTACK_HIT_FRAME // Si se encuentra en el frame de daño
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
                enemy->weapon_offset, enemy->weapon_offset,
                u, v,
                r, g, b, enemy->direction, 0, Z_ENEMY);
        } else if (enemy->weaponType == WEAPON_TYPE_PROJECTILE && !enemy->weapon_fired)
        {
            enemy->weapon_fired = 1;
            enemy->projectile_u = u;
            enemy->projectile_v = v;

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

        // Se aumenta weapon_offset tanto V como Y para eliminar el dibujo del arma y ajustar la posicion
        v+=enemy->weapon_offset; // Aumentar weapon_offset de arma posiciones en V para recortar el sprite
        screen_y+=enemy->weapon_offset; // Aumentar la posicion en y a weapon_offset para compenzar el valor de v
    }

    // Dibuja el arma arrojadiza
    if (enemy->weaponType == WEAPON_TYPE_PROJECTILE && enemy->projectile_active)
    {
        int32_t projectile_x =
            (enemy->projectile_x_fp >> GROUND_ENEMY_FP_SHIFT) - cam_x + (enemy->direction ? GROUND_ENEMY_FRAME_W / 2 : 0);
        int32_t projectile_y =
            (enemy->projectile_y_fp >> GROUND_ENEMY_FP_SHIFT) - cam_y;

        render_poly_ft4_z(
            s_ground_enemy_tims[GROUND_ENEMY_COUNT-1],
            projectile_x, projectile_y,
            enemy->weapon_offset, enemy->weapon_offset,
            enemy->projectile_u, enemy->projectile_v,
            r, g, b, enemy->direction, 0, Z_ENEMY);
    }

    render_poly_ft4_z(
        s_ground_enemy_tims[index],
        screen_x, screen_y,
        GROUND_ENEMY_FRAME_W, GROUND_ENEMY_FRAME_H,
        u, v, r, g, b,
        enemy->direction, 0, Z_ENEMY);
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
        enemy->state != GROUND_ENEMY_STATE_ATTACKING ||
        enemy->anim.current_frame <= GROUND_ENEMY_ATTACK_HIT_FRAME)
    {
        return 0;
    }

    int32_t weapon_size = enemy->weapon_offset;
    int32_t weapon_x;

    if (enemy->direction)
    {
        weapon_x = enemy->x + weapon_size - 1;
    }
    else
    {
        weapon_x = enemy->x - weapon_size;
    }

    int32_t weapon_y = enemy->y + (weapon_size * 2);

    if (out_x) *out_x = weapon_x;
    if (out_y) *out_y = weapon_y;
    if (out_w) *out_w = weapon_size;
    if (out_h) *out_h = weapon_size;

    return 1;
}