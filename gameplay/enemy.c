#include <stdio.h>
#include "enemy.h"
#include "bat.h"
#include "zombie.h"
#include "merman.h"
#include "ground_enemy.h"
#include "flying_demon.h"
#include "iori.h"
#include "oziel.h"
#include "misc.h"
#include "../world/level_config.h"

#define ENEMY_SUBENEMY_BODY_VISIBLE_FRAMES 60

typedef struct
{
    void (*start)(Enemy *enemy);
    void (*update)(
        Enemy *enemy,
        int32_t many_x,
        int32_t many_y,
        int32_t level_w,
        int32_t level_h);
    void (*render)(Enemy *enemy, int32_t cam_x, int32_t cam_y);
} EnemyDeathOps;

static const EnemyDeathOps s_enemy_death_ops[ENEMY_TYPE_COUNT] = {
    [ENEMY_BAT] = {
        .start = bat_start_death,
        .update = bat_update,
        .render = bat_render
    },
    [ENEMY_IORI] = {
        .start = iori_start_death,
        .update = iori_update,
        .render = iori_render
    }
};

static const EnemyDeathOps *enemy_get_death_ops(EnemyType type)
{
    if ((uint32_t)type >=
        (uint32_t)(sizeof(s_enemy_death_ops) / sizeof(s_enemy_death_ops[0])))
    {
        return NULL;
    }

    const EnemyDeathOps *ops = &s_enemy_death_ops[type];
    if (!ops->start && !ops->update && !ops->render)
        return NULL;

    return ops;
}

void enemy_begin_death(Enemy *enemy)
{
    if (!enemy || enemy->is_dying)
        return;

    enemy->is_dying = 1;
    enemy->death_timer = 0;
    enemy->death_state = 0;
    enemy->invulnerable_timer = 0;
    enemy->projectile_active = 0;

    const EnemyDeathOps *ops = enemy_get_death_ops(enemy->type);
    if (ops && ops->start)
        ops->start(enemy);
}

static uint32_t s_death_flame_seed = 0x5a17e1;

static uint16_t death_flame_rand(void)
{
    s_death_flame_seed = s_death_flame_seed * 1103515245 + 12345;
    return (uint16_t)((s_death_flame_seed >> 16) & 0x7FFF);
}

static void enemy_update_death_flames(Enemy *enemy)
{
    /* Generar flamas deterministas dentro del hitbox del enemigo */
    if ((enemy->death_timer % 3) == 0)
    {
        int32_t center_x = enemy->x + (enemy->col_w / 2);
        int32_t center_y = enemy->y + (enemy->col_h / 2);

        if (enemy->col_w > 16)
        {
            int32_t span_x = enemy->col_w - 12;
            center_x = enemy->x + 6 + (int32_t)(death_flame_rand() % span_x);
        }
        else
        {
            center_x = enemy->x + (enemy->col_w / 2) + ((death_flame_rand() % 9) - 4);
        }

        if (enemy->col_h > 16)
        {
            int32_t span_y = enemy->col_h - 12;
            center_y = enemy->y + 6 + (int32_t)(death_flame_rand() % span_y);
        }
        else
        {
            center_y = enemy->y + (enemy->col_h / 2) + ((death_flame_rand() % 9) - 4);
        }

        misc_death_flame_spawn(center_x, center_y);
    }
}

int enemy_system_init(uint8_t currentLevel, uint8_t currentRoom)
{
    if (currentLevel < 1 || currentLevel > LEVELS_COUNT)
        return -1;

    const LEVEL_WORLD *level = LEVELS_INFO[currentLevel - 1];
    if (!level || currentRoom < 1 || currentRoom > level->rooms)
        return -1;

    const LEVEL_DATA *room_data = &level->level_data[currentRoom - 1];

    /*
     * Enemy TIMs reuse VRAM regions across different enemy types. Any previous
     * room upload can therefore invalidate every cache entry.
     */
    bat_invalidate_texture_cache();
    zombie_invalidate_texture_cache();
    merman_invalidate_texture_cache();
    flying_demon_invalidate_texture_cache();
    iori_invalidate_texture_cache();
    oziel_invalidate_texture_cache();
    ground_enemy_invalidate_texture_cache();

    uint8_t need_bat = 0;
    uint8_t need_zombie = 0;
    uint8_t need_ground_enemy[ENEMY_TYPE_COUNT] = { 0 };
    uint8_t need_merman = 0;
    uint8_t need_flying_demon = 0;
    uint8_t need_iori = 0;
    uint8_t need_oziel = 0;

    for (uint8_t i = 0; i < MAX_ROOM_ENEMIES; i++)
    {
        switch (room_data->enemies[i].type)
        {
        case ENEMY_NONE:
            break;
        case ENEMY_BAT:
            need_bat = 1;
            break;
        case ENEMY_ZOMBIE:
            need_zombie = 1;
            break;
        case ENEMY_SKELETON:
        case ENEMY_BLOODY_ZOMBIE:
        case ENEMY_AXE_LORD_BLUE:
        case ENEMY_SOLDIER_LANCE:
            need_ground_enemy[room_data->enemies[i].type] = 1;
            break;
        case ENEMY_MERMAN:
            need_merman = 1;
            break;
        case ENEMY_FLYING_DEMON:
            need_flying_demon = 1;
            break;
        case ENEMY_IORI:
            need_iori = 1;
            break;
        case ENEMY_OZIEL:
            need_oziel = 1;
            break;
        default:
            printf("Tipo de enemigo invalido (%d), nivel %u, habitacion %u\n",
                   (int)room_data->enemies[i].type,
                   (unsigned)currentLevel,
                   (unsigned)currentRoom);
            return -1;
        }
    }

    uint8_t all_loaded = 1;

    if (need_bat && !bat_init())
        all_loaded = 0;
    if (need_zombie && !zombie_init())
        all_loaded = 0;
    if (need_merman && !merman_init())
        all_loaded = 0;
    for (uint8_t type = 0; type < ENEMY_TYPE_COUNT; type++)
    {
        if (need_ground_enemy[type] &&
            !ground_enemy_init((EnemyType)type))
        {
            all_loaded = 0;
        }
    }
    if (need_flying_demon && !flying_demon_init())
        all_loaded = 0;
    if (need_iori && !iori_init())
        all_loaded = 0;
    if (need_oziel && !oziel_init())
        all_loaded = 0;

    return all_loaded ? 0 : -1;
}

void enemy_init(Enemy *enemy, EnemyType type, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    enemy->type = type;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->hit_this_attack = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;

    if (ground_enemy_supports_type(type))
    {
        ground_enemy_setup(enemy, type, x, y);
        return;
    }

    switch (type)
    {
    case ENEMY_BAT:
        bat_setup(enemy, x, y);
        break;
    case ENEMY_ZOMBIE:
        zombie_setup(enemy, x, y);
        break;
    case ENEMY_MERMAN:
        merman_setup(enemy, x, y);
        break;
    case ENEMY_FLYING_DEMON:
        flying_demon_setup(enemy, x, y);
        break;
    case ENEMY_IORI:
        iori_setup(enemy, x, y);
        break;
    case ENEMY_OZIEL:
        oziel_setup(enemy, x, y);
        break;
    default:
        enemy->active = 0;
        break;
    }
}

void enemy_reset(Enemy *enemy)
{
    if (!enemy || enemy->type == ENEMY_NONE)
        return;

    uint8_t configured_level = enemy->level;
    enemy_init(enemy, enemy->type, enemy->initial_x, enemy->initial_y);
    if (configured_level > 0)
        enemy->level = configured_level;
}

void enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h)
{
    if (!enemy)
        return;

    /* Manejo del estado de muerte */
    if (enemy->is_dying)
    {
        enemy->death_timer++;

        const EnemyDeathOps *ops = enemy_get_death_ops(enemy->type);

        if (ops && ops->update)
        {
            ops->update(enemy, many_x, many_y, level_w, level_h);
        }
        else
        {
            enemy_update_death_flames(enemy);
        }

        if (enemy->death_timer >= enemy->death_duration)
        {
            enemy->is_dying = 0;
            if (enemy->type == ENEMY_MERMAN)
            {
                merman_begin_respawn(enemy);
            }
            else
            {
                enemy->active = 0;
                if (enemy->type == ENEMY_ZOMBIE)
                {
                    enemy->state = ZOMBIE_STATE_RESPAWN_WAIT;
                    enemy->respawn_timer = 75;
                }
                else if (enemy->progress_id != 0)
                {
                    enemy->type = ENEMY_NONE;
                }
            }
        }
        return;
    }

    /* Para enemigos que admiten ciclo de reaparición aunque estén inactivos (ej. ZOMBIE) */
    if (!enemy->active && enemy->type != ENEMY_ZOMBIE)
        return;

    if (enemy->invulnerable_timer > 0)
    {
        enemy->invulnerable_timer--;
    }

    if (ground_enemy_supports_type(enemy->type))
    {
        ground_enemy_update(enemy, many_x, many_y);
        return;
    }

    switch (enemy->type)
    {
    case ENEMY_BAT:
        bat_update(enemy, many_x, many_y, level_w, level_h);
        break;
    case ENEMY_ZOMBIE:
        zombie_update(enemy, many_x, many_y, level_w, level_h);
        break;
    case ENEMY_MERMAN:
        merman_update(enemy, many_x, many_y, level_w, level_h);
        break;
    case ENEMY_FLYING_DEMON:
        flying_demon_update(enemy, many_x, many_y, level_w, level_h);
        break;
    case ENEMY_IORI:
        iori_update(enemy, many_x, many_y, level_w, level_h);
        break;
    case ENEMY_OZIEL:
        oziel_update(enemy);
        break;
    default:
        break;
    }
}

void enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active)
        return;

    if (enemy->is_dying)
    {
        const EnemyDeathOps *ops = enemy_get_death_ops(enemy->type);

        if (ops && ops->render)
        {
            ops->render(enemy, cam_x, cam_y);
            return;
        }

        if (enemy->category != ENEMY_CATEGORY_SUBENEMY ||
            enemy->death_timer >= ENEMY_SUBENEMY_BODY_VISIBLE_FRAMES)
        {
            return;
        }
    }

    if (ground_enemy_supports_type(enemy->type))
    {
        ground_enemy_render(enemy, cam_x, cam_y);
        return;
    }

    switch (enemy->type)
    {
    case ENEMY_BAT:
        bat_render(enemy, cam_x, cam_y);
        break;
    case ENEMY_ZOMBIE:
        zombie_render(enemy, cam_x, cam_y);
        break;
    case ENEMY_MERMAN:
        merman_render(enemy, cam_x, cam_y);
        break;
    case ENEMY_FLYING_DEMON:
        flying_demon_render(enemy, cam_x, cam_y);
        break;
    case ENEMY_IORI:
        iori_render(enemy, cam_x, cam_y);
        break;
    case ENEMY_OZIEL:
        oziel_render(enemy, cam_x, cam_y);
        break;
    default:
        break;
    }
}

uint8_t enemy_take_damage(Enemy *enemy, uint16_t damage)
{
    if (!enemy || !enemy->active || enemy->is_dying)
        return 0;

    switch (enemy->type)
    {
    case ENEMY_ZOMBIE:
        return zombie_take_damage(enemy, damage);
    case ENEMY_MERMAN:
        return merman_take_damage(enemy, damage);
    case ENEMY_IORI:
        return iori_take_damage(enemy, damage);
    case ENEMY_OZIEL:
        return oziel_take_damage(enemy, damage);
    default:
        break;
    }

    if (enemy->invulnerable_timer > 0)
        return 0;

    enemy->hp -= (int16_t)damage;
    enemy->invulnerable_timer = 10; /* Frames de parpadeo/inmunidad */

    if (enemy->hp <= 0)
    {
        enemy->hp = 0;
        enemy_begin_death(enemy);
        return 1; /* Derrotado */
    }

    return 0;
}
