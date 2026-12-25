#include <stdio.h>

#include "oziel.h"

#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"

static CD_TEXTURE s_tim_oziel;
static CD_TEXTURE s_tim_oziel_attack;
static CD_TEXTURE s_tim_oziel_face;
static uint8_t s_oziel_tims_loaded = 0;

#define OZIEL_COL_W 20
#define OZIEL_COL_H 64
#define OZIEL_ATTACK_DAMAGE 3000
#define OZIEL_ATTACK_ACTIVE_FRAME 6

static void oziel_change_state(Enemy *enemy, OzielState new_state)
{
    enemy->state = (uint8_t)new_state;
    enemy->anim.current_frame = 0;
    enemy->anim.anim_timer = 0;
    enemy->anim.anim_dir = 1;

    switch (new_state)
    {
        case OZIEL_STATE_IDLE:
        case OZIEL_STATE_TALK:
            enemy->anim.w = OZIEL_COL_W;
            enemy->anim.h = OZIEL_COL_H;
            enemy->anim.u = 0;
            enemy->anim.v = 0;
            enemy->anim.total_frames = 1;
            enemy->anim.anim_speed = 0;
            enemy->damage = 0;
            break;
        case OZIEL_STATE_INSTALL_KILL:
            enemy->anim.w = 128;
            enemy->anim.h = 128;
            enemy->anim.u = 0;
            enemy->anim.v = 0;
            enemy->anim.total_frames = 8;
            enemy->anim.anim_speed = 12;
            enemy->damage = 0;
            break;
    }
}

static uint8_t oziel_charge_pager_times = 0;

static uint8_t oziel_update_install_kill(SPRITE_OBJECT *anim)
{
    if (!anim || anim->total_frames <= 1)
        return 1;

    if (anim->current_frame >= anim->total_frames - 1)
    {
        if (anim->anim_timer < anim->anim_speed)
            anim->anim_timer++;

        return anim->anim_timer >= anim->anim_speed;
    }

    anim->anim_timer++;
    if (anim->anim_timer < anim->anim_speed)
        return 0;

    anim->anim_timer = 0;

    if(anim->current_frame == 0) oziel_charge_pager_times = 0;

    if ((anim->current_frame == 4 || anim->current_frame == 5) && oziel_charge_pager_times < 5){
        oziel_charge_pager_times++;
        if (anim->current_frame == 4) anim->current_frame++;
        else anim->current_frame--;
    } else anim->current_frame++;

    return 0;
}

uint8_t oziel_init(void)
{
    if (s_oziel_tims_loaded)
        return 1;

    int r1 = cd_load_image("\\ASSETS\\IMG\\OZ\\OZSPRT.TIM", &s_tim_oziel);
    int r2 = cd_load_image("\\ASSETS\\IMG\\OZ\\OZATK.TIM", &s_tim_oziel_attack);
    int r3 = cd_load_image("\\ASSETS\\IMG\\OZ\\OZFACE.TIM", &s_tim_oziel_face);

    if (r1 == 0 && r2 == 0 && r3 == 0)
    {
        s_oziel_tims_loaded = 1;
        return 1;
    }

    printf("Error cargando texturas de Oziel: %d, %d, %d\n", r1, r2, r3);
    return 0;
}

void oziel_invalidate_texture_cache(void)
{
    s_oziel_tims_loaded = 0;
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
    enemy->level = 1;
    enemy->invulnerable_timer = 0;
    enemy->category = ENEMY_CATEGORY_NORMAL;
    enemy->is_dying = 0;
    enemy->death_timer = 0;
    enemy->death_duration = ENEMY_DEATH_DURATION_NORMAL;
    enemy->death_state = 0;

    enemy->anim.w = OZIEL_COL_W;
    enemy->anim.h = OZIEL_COL_H;
    enemy->anim.u = 0;
    enemy->anim.v = 0;
    enemy->anim.total_frames = 1;
}

void oziel_render(Enemy *enemy, int32_t cam_x, int32_t cam_y)
{
    if (!enemy || !enemy->active || !s_oziel_tims_loaded)
        return;

    uint8_t flip_u = (enemy->direction == 0) ? 1 : 0;
    int32_t draw_x = enemy->x - cam_x;
    int32_t draw_y = enemy->y - cam_y;

    CD_TEXTURE attack_tim;
    CD_TEXTURE *cur_tim = &s_tim_oziel;
    uint8_t u = 0, v = 0;
    uint32_t w = enemy->anim.w;
    uint32_t h = enemy->anim.h;

    switch ((OzielState)enemy->state)
    {
    case OZIEL_STATE_INSTALL_KILL:
        attack_tim = s_tim_oziel_attack;
        cur_tim = &attack_tim;
        {
            uint8_t frame = enemy->anim.current_frame;

            if (frame >= enemy->anim.total_frames)
                frame = enemy->anim.total_frames - 1;

            uint32_t frame_x = frame * w;
            uint32_t page_x = (frame_x / 256u) * 256u;

            if (cd_texture_advance_x(&attack_tim, page_x) != 0)
                return;
            u = (uint8_t)(frame_x % 256u);
        }
        {
            int32_t draw_x_offset = (int32_t)w / 2 - OZIEL_COL_W;

            if (enemy->anim.current_frame == 4)
                draw_x_offset += 2;
            else if (enemy->anim.current_frame == 5)
                draw_x_offset -= 2;
            else if (enemy->anim.current_frame > 5 &&
                     enemy->anim.current_frame < enemy->anim.total_frames)
                draw_x_offset = 96;

            draw_x -= draw_x_offset;
        }
        draw_y -= OZIEL_COL_H;
        break;

    default:
        break;
    }

    render_poly_ft4_z(
        *cur_tim,
        draw_x, draw_y,
        w, h,
        u, v,
        128, 128, 128,
        flip_u, 0, Z_ENEMY);
}

void oziel_update(Enemy *enemy)
{
    if (!enemy || !enemy->active) return;
    if (enemy->state == OZIEL_STATE_IDLE) enemy->state == OZIEL_STATE_TALK;
    else if (enemy->state == OZIEL_STATE_INSTALL_KILL) {
        oziel_update_install_kill(&enemy->anim);
        // if (oziel_update_install_kill(&enemy->anim))
        // {
        //     oziel_change_state(enemy, OZIEL_STATE_IDLE);
        //     return;
        // }

        enemy->damage = enemy->anim.current_frame >= OZIEL_ATTACK_ACTIVE_FRAME
            ? OZIEL_ATTACK_DAMAGE
            : 0;
    }
    else enemy->state = OZIEL_STATE_IDLE;
}

uint8_t oziel_get_attack_hitbox(const Enemy *enemy, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h)
{
    if (!enemy ||
        !enemy->active ||
        enemy->is_dying ||
        enemy->state != OZIEL_STATE_INSTALL_KILL ||
        enemy->anim.current_frame < OZIEL_ATTACK_ACTIVE_FRAME)
    {
        return 0;
    }

    if (out_x) *out_x = enemy->x - 96;
    if (out_y) *out_y = enemy->y - OZIEL_COL_H;
    if (out_w) *out_w = (int32_t)enemy->anim.w;
    if (out_h) *out_h = (int32_t)enemy->anim.h;

    return 1;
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
    audio_play_sfx(AUDIO_SFX_OZIEL_ATTACK, SPEED_0_75X);
    oziel_change_state(enemy, OZIEL_STATE_INSTALL_KILL);
    return 0;
}

void oziel_render_face(int32_t x, int32_t y)
{
    if (!s_oziel_tims_loaded) return;
    /* Renderizado del retrato en primer plano de UI (z = 0) sobre el marco */
    render_sprt_z(s_tim_oziel_face, x, y, 64, 64, 0, 128, 128, 128, 128, 0);
}