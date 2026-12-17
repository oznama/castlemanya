#include "misc.h"

#include <stdio.h>
#include <psxgpu.h>

#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../graphics/sprite.h"
#include "../helpers/collisions.h"

#define HEALTH_BAR_SPRITES 3
#define RELICS_SPRITES 7
#define RELIC_AURA_FRAME_COUNT 4
#define RELIC_AURA_FRAME_SPEED 8
#define RELIC_AURA_SIZE 16
#define RELIC_AURA_V 176
#define MISC_SPRITES 4
#define MISC_CASH_GRAVITY 1
#define MISC_CASH_MAX_FALL_SPEED 4
#define HIT_EFFECT_MAX 24
#define HIT_EFFECT_FRAME_COUNT 3
#define HIT_EFFECT_FRAME_SPEED 4
#define HIT_EFFECT_SIZE 16

#define DEATH_FLAME_MAX 24
#define DEATH_FLAME_FRAME_COUNT 3
#define DEATH_FLAME_FRAME_SPEED 4
#define DEATH_FLAME_SIZE 16

CD_TEXTURE relics_tim;

typedef struct
{
    int32_t x;
    int32_t y;
    uint8_t frame;
    uint8_t timer;
    uint8_t active;
} HitEffect;

typedef struct
{
    int32_t x;
    int32_t y;
    uint8_t frame;
    uint8_t timer;
    uint8_t active;
} DeathFlame;

static HitEffect s_hit_effects[HIT_EFFECT_MAX];
static DeathFlame s_death_flames[DEATH_FLAME_MAX];

void misc_init(void)
{
    cd_load_image("\\ASSETS\\IMG\\MANY\\MANYMISC.TIM", &relics_tim);
}

void misc_render_icon(int32_t x, int32_t y, uint8_t u, uint8_t v, uint8_t width, uint8_t height)
{
    render_poly_ft4(
        relics_tim,
        x, y,
        width, height,
        u, v,
        128, 128, 128,
        0, 0);
}

uint8_t misc_hit_effect_spawn(int32_t center_x, int32_t center_y)
{
    for (uint8_t i = 0; i < HIT_EFFECT_MAX; i++)
    {
        HitEffect *effect = &s_hit_effects[i];
        if (effect->active)
            continue;

        effect->x = center_x - HIT_EFFECT_SIZE / 2;
        effect->y = center_y - HIT_EFFECT_SIZE / 2;
        effect->frame = 0;
        effect->timer = 0;
        effect->active = 1;
        return 1;
    }

    return 0;
}

void misc_hit_effects_clear(void)
{
    for (uint8_t i = 0; i < HIT_EFFECT_MAX; i++)
        s_hit_effects[i].active = 0;
}

void misc_hit_effects_render_in_camera(int32_t cam_x, int32_t cam_y)
{
    for (uint8_t i = 0; i < HIT_EFFECT_MAX; i++)
    {
        HitEffect *effect = &s_hit_effects[i];
        if (!effect->active)
            continue;

        int32_t screen_x = effect->x - cam_x;
        int32_t screen_y = effect->y - cam_y;

        if (screen_x < SCREEN_XRES &&
            screen_x + HIT_EFFECT_SIZE > 0 &&
            screen_y < SCREEN_YRES &&
            screen_y + HIT_EFFECT_SIZE > 0)
        {
            render_poly_ft4(
                relics_tim,
                screen_x, screen_y,
                HIT_EFFECT_SIZE, HIT_EFFECT_SIZE,
                (uint8_t)(16 + effect->frame * HIT_EFFECT_SIZE), 144,
                128, 128, 128,
                0, 0);
        }

        effect->timer++;
        if (effect->timer >= HIT_EFFECT_FRAME_SPEED)
        {
            effect->timer = 0;
            effect->frame++;

            if (effect->frame >= HIT_EFFECT_FRAME_COUNT)
                effect->active = 0;
        }
    }
}

uint8_t misc_death_flame_spawn(int32_t center_x, int32_t center_y)
{
    audio_play_sfx(AUDIO_SFX_BURN, SPEED_1X);

    int16_t oldest_index = -1;
    uint16_t max_age = 0;

    for (uint8_t i = 0; i < DEATH_FLAME_MAX; i++)
    {
        DeathFlame *flame = &s_death_flames[i];
        if (!flame->active)
        {
            flame->x = center_x - DEATH_FLAME_SIZE / 2;
            flame->y = center_y - DEATH_FLAME_SIZE / 2;
            flame->frame = 0;
            flame->timer = 0;
            flame->active = 1;
            return 1;
        }

        uint16_t age = (uint16_t)(flame->frame * DEATH_FLAME_FRAME_SPEED + flame->timer);
        if (age >= max_age)
        {
            max_age = age;
            oldest_index = (int16_t)i;
        }
    }

    /* Si se alcanza el límite de flamas activas simultáneas, reciclar la más avanzada */
    if (oldest_index >= 0)
    {
        DeathFlame *flame = &s_death_flames[oldest_index];
        flame->x = center_x - DEATH_FLAME_SIZE / 2;
        flame->y = center_y - DEATH_FLAME_SIZE / 2;
        flame->frame = 0;
        flame->timer = 0;
        flame->active = 1;
        return 1;
    }

    return 0;
}

void misc_death_flames_clear(void)
{
    for (uint8_t i = 0; i < DEATH_FLAME_MAX; i++)
    {
        s_death_flames[i].active = 0;
    }
}

void misc_death_flames_render_in_camera(int32_t cam_x, int32_t cam_y)
{
    for (uint8_t i = 0; i < DEATH_FLAME_MAX; i++)
    {
        DeathFlame *flame = &s_death_flames[i];
        if (!flame->active)
            continue;

        int32_t screen_x = flame->x - cam_x;
        int32_t screen_y = flame->y - cam_y;

        if (screen_x < SCREEN_XRES &&
            screen_x + DEATH_FLAME_SIZE > 0 &&
            screen_y < SCREEN_YRES &&
            screen_y + DEATH_FLAME_SIZE > 0)
        {
            render_poly_ft4_z(
                relics_tim,
                screen_x, screen_y,
                DEATH_FLAME_SIZE, DEATH_FLAME_SIZE,
                (uint8_t)(64 + flame->frame * DEATH_FLAME_SIZE), 176,
                128, 128, 128,
                0, 0, Z_ENEMY_WEAPON);
        }

        flame->timer++;
        if (flame->timer >= DEATH_FLAME_FRAME_SPEED)
        {
            flame->timer = 0;
            flame->frame++;

            if (flame->frame >= DEATH_FLAME_FRAME_COUNT)
            {
                flame->active = 0;
            }
        }
    }
}

uint8_t relic_render_in_camera(MiscObject *relicObject, int32_t cam_x, int32_t cam_y, int32_t x, int32_t y, int32_t width, int32_t height)
{
    SPRITE_OBJECT relic_sprites[RELICS_SPRITES] = {
        // El 0 se omite
        [RELIC_IORI_HIDEOUT_KEY] = {.u = 112, .v = 128},
        [RELIC_VAMPIRE_KILLER] = {.u = 0, .v = 128},
        [RELIC_DOBLE_JUMP] = {.u = 16, .v = 128},
        [RELIC_CROSS] = {.u = 32, .v = 128},
        [RELIC_TAROT_CARD] = {.u = 48, .v = 128},
        [RELIC_HIGH_JUMP] = {.u = 0, .v = 144}};

    if (++relicObject->current_frame >= 6)
    {
        relicObject->current_frame = 0;
        if (relicObject->vertical_direction > 0)
        {
            relicObject->offset_y++;
            if (relicObject->offset_y >= 10)
                relicObject->vertical_direction = -1;
        }
        else
        {
            relicObject->offset_y--;
            if (relicObject->offset_y == 0)
                relicObject->vertical_direction = 1;
        }
    }

    int32_t screen_x = (int32_t)relicObject->x - cam_x;
    int32_t screen_y = relicObject->y - relicObject->offset_y - cam_y;

    /* Detección de colisión usando aritmética entera pura en coordenadas de mundo */
    int32_t relic_world_y = relicObject->y - relicObject->offset_y;
    if (check_collision_box_int(x, y, width, height,
                                relicObject->x, relic_world_y, 16, 16))
    {
        relicObject->active = 0;
        return 1;
    }

    relicObject->aura_timer++;
    if (relicObject->aura_timer >= RELIC_AURA_FRAME_SPEED)
    {
        relicObject->aura_timer = 0;
        relicObject->aura_frame++;

        if (relicObject->aura_frame >= RELIC_AURA_FRAME_COUNT)
            relicObject->aura_frame = 0;
    }

    if (screen_x < SCREEN_XRES && screen_x + 16 > 0 && screen_y < SCREEN_YRES && screen_y + 16 > 0)
    {
        render_sprt(
            relics_tim,
            screen_x, screen_y-3,
            RELIC_AURA_SIZE, RELIC_AURA_SIZE,
            (uint8_t)(relicObject->aura_frame * RELIC_AURA_SIZE),
            RELIC_AURA_V,
            128, 128, 128);

        render_sprt(
            relics_tim,
            screen_x,
            screen_y,
            16, 16,
            relic_sprites[relicObject->type].u,
            relic_sprites[relicObject->type].v,
            128, 128, 128);
    }

    return 0;
}

int16_t misc_render_in_camera(MiscObject *miscObject, int32_t cam_x, int32_t cam_y, int32_t x, int32_t y, int32_t width, int32_t height)
{
    SPRITE_OBJECT misc_sprites[MISC_SPRITES] = {
        [0] = {.u = 0, .v = 160},
        [1] = {.u = 16, .v = 160},
        [2] = {.u = 32, .v = 160},
        [3] = {.u = 48, .v = 160}};

    int32_t sprite_index = (int32_t)miscObject->type - MISC_CANDLE;
    if (sprite_index < 0 || sprite_index >= MISC_SPRITES)
        return 0;

    // TODO Este efecto no aplica para todos, en este caso aplica para las velas
    if (miscObject->type == MISC_CANDLE && ++miscObject->current_frame >= 4)
    {
        miscObject->current_frame = 0;
        miscObject->horizontal_direction = miscObject->horizontal_direction ? 0 : 1;
    }

    int32_t screen_x = (int32_t)miscObject->x - cam_x;
    int32_t screen_y = miscObject->y - miscObject->offset_y - cam_y;

    /* Si se pasan dimensiones válidas, comprobar colisión con coordenadas de mundo */
    if (width > 0 && height > 0)
    {
        int32_t misc_world_y = miscObject->y - miscObject->offset_y;
        if (check_collision_box_int(x, y, width, height,
                                    miscObject->x, misc_world_y, 16, 16))
        {
            return 1;
        }
    }

    if (screen_x < SCREEN_XRES &&
    screen_x + 16 > 0 &&
    screen_y < SCREEN_YRES &&
    screen_y + 16 > 0)
    {
        render_poly_ft4_z(
            relics_tim,
            screen_x, screen_y,
            16, 16,
            misc_sprites[sprite_index].u,
            misc_sprites[sprite_index].v,
            miscObject->r ? miscObject->r : 128,
            miscObject->g ? miscObject->g : 128,
            miscObject->b ? miscObject->b : 128,
            miscObject->horizontal_direction, 0, Z_MISC);
    }

    return 0;
}

void misc_update(MiscObject *miscObject, const DynamicLevel *level)
{
    if (miscObject->type != MISC_CASH || !miscObject->falling)
        return;

    int32_t x = miscObject->x;
    int32_t y = miscObject->y;
    int32_t velocity_x = 0;
    bool grounded = false;

    if (miscObject->velocity_y < MISC_CASH_MAX_FALL_SPEED)
        miscObject->velocity_y += MISC_CASH_GRAVITY;

    level_resolve_entity_collision(
        level, &x, &y, &velocity_x, &miscObject->velocity_y,
        16, 16, -1, &grounded);

    miscObject->x = x;
    miscObject->y = y;

    if (grounded)
    {
        miscObject->velocity_y = 0;
        miscObject->falling = 0;
    }
}

int calculate_percentage(uint8_t totalpx, int total, int current)
{
    if (total <= 0 || current <= 0)
        return 0;

    if (current >= total)
        return totalpx;

    return (int)(totalpx * current) / total;
}

void render_health_bar(uint16_t max_hp, uint16_t hp, uint8_t max_mp, uint8_t mp) {
    SPRITE_OBJECT health_bar_sprites[HEALTH_BAR_SPRITES] = {
        [0] = {.u = 64, .v = 128, .w = 24, .h = 16},
        [1] = {.u = 88, .v = 128, .w = 8, .h = 16},
        [2] = {.u = 96, .v = 128, .w = 16, .h = 16}};

    uint16_t x = 8, y = 16, w = 74, h = 4;

    char str_level[6];
    sprintf(str_level, "%d", hp);
    render_text(x + (hp < 10 ? 4 : 0), y + 9, 0, str_level);

    render_rect(x+20, y+4, calculate_percentage(w, max_hp, hp), h, 237, 28, 36);
    if (max_mp) {
        render_rect(x+20, y+9, calculate_percentage(w, max_mp, mp), h, 63, 72, 204);
    }

    render_sprt(
        relics_tim,
        x,
        y,
        health_bar_sprites[0].w,
        health_bar_sprites[0].h,
        health_bar_sprites[0].u,
        health_bar_sprites[0].v,
        128, 128, 128);

    x+=24;

    for(int i=0; i<8; i++) {
        render_sprt(
        relics_tim,
        x,
        y,
        health_bar_sprites[1].w,
        health_bar_sprites[1].h,
        health_bar_sprites[1].u,
        health_bar_sprites[1].v,
        128, 128, 128);
        x+=8;
    }

    render_sprt(
        relics_tim,
        x,
        y,
        health_bar_sprites[2].w,
        health_bar_sprites[2].h,
        health_bar_sprites[2].u,
        health_bar_sprites[2].v,
        128, 128, 128);
}