#include "enemy.h"
#include "bat.h"
#include "zombie.h"
#include "ground_enemy.h"
#include "flying_demon.h"
#include "iori.h"

void enemy_system_init(uint8_t currentLevel, uint8_t currentRoom)
{
    switch (currentLevel)
    {
    case 1:
        if (currentRoom == 8)
        {
            iori_init();
        }
        else
        {
            bat_init();
            zombie_init();
            ground_enemy_init();
            flying_demon_init();
        }
        break;
    default:
        break;
    }
}

void enemy_init(Enemy *enemy, EnemyType type, int32_t x, int32_t y)
{
    if (!enemy)
        return;

    enemy->type = type;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->hit_this_attack = 0;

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
    case ENEMY_FLYING_DEMON:
        flying_demon_setup(enemy, x, y);
        break;
    case ENEMY_IORI:
        iori_setup(enemy, x, y);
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

    enemy_init(enemy, enemy->type, enemy->initial_x, enemy->initial_y);
}

void enemy_update(Enemy *enemy, int32_t many_x, int32_t many_y, int32_t level_w, int32_t level_h)
{
    if (!enemy)
        return;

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
    case ENEMY_FLYING_DEMON:
        flying_demon_update(enemy, many_x, many_y, level_w, level_h);
        break;
    case ENEMY_IORI:
        iori_update(enemy, many_x, many_y, level_w, level_h);
        break;
    default:
        break;
    }
}

void enemy_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active)
        return;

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
    case ENEMY_FLYING_DEMON:
        flying_demon_render(enemy, cam_x, cam_y);
        break;
    case ENEMY_IORI:
        iori_render(enemy, cam_x, cam_y);
        break;
    default:
        break;
    }
}

uint8_t enemy_take_damage(Enemy *enemy, uint16_t damage)
{
    if (!enemy || !enemy->active)
        return 0;

    switch (enemy->type)
    {
    case ENEMY_ZOMBIE:
        return zombie_take_damage(enemy, damage);
    case ENEMY_IORI:
        return iori_take_damage(enemy, damage);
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
        enemy->active = 0;
        return 1; /* Derrotado */
    }

    return 0;
}
