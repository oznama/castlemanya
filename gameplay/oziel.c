#include <stdio.h>

#include "oziel.h"

#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

static CD_TEXTURE s_tim_oziel;
static CD_TEXTURE s_tim_oziel_face;
static uint8_t s_oziel_tims_loaded = 0;

#define OZIEL_COL_W 20
#define OZIEL_COL_H 64

uint8_t oziel_init(void)
{
    if (s_oziel_tims_loaded)
        return 1;

    int r1 = cd_load_image("\\ASSETS\\IMG\\OZ\\OZSPRT.TIM", &s_tim_oziel);
    int r2 = cd_load_image("\\ASSETS\\IMG\\OZ\\OZFACE.TIM", &s_tim_oziel_face);

    if (r1 == 0 && r2 == 0)
    {
        s_oziel_tims_loaded = 1;
        return 1;
    }

    printf("Error cargando texturas de Oziel: %d, %d\n", r1, r2);
    return 0;
}

void oziel_setup(Enemy *enemy, int32_t x, int32_t y)
{
    if (!enemy) return;
    enemy->type = ENEMY_OZIEL;
    enemy->active = 1;
    enemy->state = OZIEL_STATE_IDLE;
    enemy->initial_x = x;
    enemy->initial_y = y;
    enemy->x = x;
    enemy->y = y;
    enemy->direction = 0;

    enemy->col_w = OZIEL_COL_W;
    enemy->col_h = OZIEL_COL_H;

    enemy->weaponType = WEAPON_TYPE_NONE;
    enemy->damage = 0;
    enemy->exp = 0;
    enemy->invulnerable_timer = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->has_custom_death = 0;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;
}

void oziel_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active || !s_oziel_tims_loaded)
        return;

    render_poly_ft4_z(
        s_tim_oziel,
        enemy->x - cam_x,
        enemy->y - cam_y,
        enemy->col_w,
        enemy->col_h,
        0, 0,
        128, 128, 128,
        enemy->direction == 0 ? 1 : 0, 0,
        Z_ENEMY);
}

void oziel_update(Enemy *enemy)
{
    (void)enemy;
    /*
     * TODO Pendiente para cuando many interactue con Oziel
     * Sera quien cambie el estado a Oziel
    */
    // if (!enemy || !enemy->active) return;
    // if (enemy->state == OZIEL_STATE_IDLE) enemy->state == OZIEL_STATE_TALK;
    // else enemy->state = OZIEL_STATE_IDLE;
}

uint8_t oziel_take_damage(Enemy *enemy, uint16_t damage)
{
    if (!enemy || !enemy->active)
        return 0;

    if (enemy->invulnerable_timer > 0)
        return 0;

    // enemy->hp -= (int16_t)damage;
    // enemy->invulnerable_timer = 64; /* I-frames mientras se recupera */

    // if (enemy->hp <= 0)
    // {
    //     enemy->hp = 0;
    //     enemy->active = 0;
    //     return 1; /* Derrotado */
    // }

    /*
     * TODO
     * Pendiente agregar el caso cuando a many se le ocurra darle un reatazo a Oziel
     * * Oziel realizara un ataque devastador que le hara un instant kill a Many
     */
    // enemy->state = OZIEL_STATE_INSTALL_KILL;
    return 0;
}

void oziel_render_face(int32_t x, int32_t y)
{
    if (!s_oziel_tims_loaded) return;
    /* Renderizado del retrato en primer plano de UI (z = 0) sobre el marco */
    render_sprt_z(s_tim_oziel_face, x, y, 64, 64, 0, 128, 128, 128, 128, 0);
}