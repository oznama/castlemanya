#include "misc.h"

#include <stdio.h>
#include <psxgpu.h>

#include "../engine/audio.h"
#include "../engine/cd_loader.h"
#include "../graphics/graphic.h"
#include "../graphics/sprite.h"
#include "../helpers/collisions.h"
#include "many.h"

#define MISC_SIZE 17
#define HEALTH_BAR_SPRITES 3
#define RELICS_SPRITES 7
#define RELIC_FRAME_SPEED 8
#define RELIC_AURA_FRAME_COUNT 4
#define RELIC_FLOAT_AMPLITUDE 2
#define MISC_SPRITES 5
#define MISC_GRAVITY 1
#define MISC_MAX_FALL_SPEED 4
#define HIT_EFFECT_MAX 24
#define HIT_EFFECT_FRAME_COUNT 3
#define VAMPIRE_KILLER_HIT_EFFECT_FRAME_COUNT 4
#define HIT_EFFECT_FRAME_SPEED 4

#define DEATH_FLAME_MAX 24
#define DEATH_FLAME_FRAME_COUNT 3
#define DEATH_FLAME_FRAME_SPEED 4
#define BOSS_REWARD_DESCENT_SPEED 4
#define BOSS_REWARD_HOVER_DURATION 120
#define BOSS_REWARD_BURST_MAX 4
#define BOSS_REWARD_BURST_DURATION 16

CD_TEXTURE relics_tim;

typedef struct
{
    int32_t x;
    int32_t y;
    uint8_t frame;
    uint8_t timer;
    uint8_t active;
    uint8_t vampire_killer;
} HitEffect;

typedef struct
{
    int32_t x;
    int32_t y;
    uint8_t frame;
    uint8_t timer;
    uint8_t active;
} DeathFlame;

typedef struct
{
    int32_t x;
    int32_t y;
    uint8_t timer;
    uint8_t active;
} BossRewardBurst;

static HitEffect s_hit_effects[HIT_EFFECT_MAX];
static DeathFlame s_death_flames[DEATH_FLAME_MAX];
static BossRewardBurst s_boss_reward_bursts[BOSS_REWARD_BURST_MAX];

static const int8_t s_boss_reward_wave[32] = {
    0, 1, 2, 3, 3, 4, 4, 4,
    4, 4, 4, 3, 3, 2, 1, 0,
    -1, -2, -3, -3, -4, -4, -4, -4,
    -4, -4, -3, -3, -2, -1, 0, 0
};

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

uint8_t misc_hit_effect_spawn(int32_t center_x, int32_t center_y, uint8_t vampire_killer)
{
    for (uint8_t i = 0; i < HIT_EFFECT_MAX; i++)
    {
        HitEffect *effect = &s_hit_effects[i];
        if (effect->active)
            continue;

        effect->x = center_x - MISC_SIZE / 2;
        effect->y = center_y - MISC_SIZE / 2;
        effect->frame = 0;
        effect->timer = 0;
        effect->active = 1;
        effect->vampire_killer = vampire_killer != 0;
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
        int32_t whip_effect_offset =
            (MANY_WHIP_HIT_EFFECT_SIZE - MISC_SIZE) / 2;
        int32_t visible_x = effect->vampire_killer
            ? screen_x - whip_effect_offset
            : screen_x;
        int32_t visible_y = effect->vampire_killer
            ? screen_y - whip_effect_offset
            : screen_y;
        int32_t visible_size = effect->vampire_killer
            ? MANY_WHIP_HIT_EFFECT_SIZE
            : MISC_SIZE;

        if (visible_x < SCREEN_XRES &&
            visible_x + visible_size > 0 &&
            visible_y < SCREEN_YRES &&
            visible_y + visible_size > 0)
        {
            if (effect->frame < HIT_EFFECT_FRAME_COUNT)
            {
                render_poly_ft4(
                    relics_tim,
                    screen_x, screen_y,
                    MISC_SIZE, MISC_SIZE,
                    (uint8_t)(MISC_SIZE + effect->frame * MISC_SIZE), 144,
                    128, 128, 128,
                    0, 0);
            }

            if (effect->vampire_killer)
                many_render_whip_hit_effect(
                    visible_x, visible_y, effect->frame);
        }

        effect->timer++;
        if (effect->timer >= HIT_EFFECT_FRAME_SPEED)
        {
            effect->timer = 0;
            effect->frame++;

            uint8_t frame_count = effect->vampire_killer
                ? VAMPIRE_KILLER_HIT_EFFECT_FRAME_COUNT
                : HIT_EFFECT_FRAME_COUNT;
            if (effect->frame >= frame_count)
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
            flame->x = center_x - MISC_SIZE / 2;
            flame->y = center_y - MISC_SIZE / 2;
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
        flame->x = center_x - MISC_SIZE / 2;
        flame->y = center_y - MISC_SIZE / 2;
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

void misc_boss_reward_burst_spawn(int32_t center_x, int32_t center_y)
{
    for (uint8_t i = 0; i < BOSS_REWARD_BURST_MAX; i++)
    {
        BossRewardBurst *burst = &s_boss_reward_bursts[i];
        if (burst->active)
            continue;

        burst->x = center_x;
        burst->y = center_y;
        burst->timer = 0;
        burst->active = 1;
        return;
    }
}

void misc_boss_reward_bursts_clear(void)
{
    for (uint8_t i = 0; i < BOSS_REWARD_BURST_MAX; i++)
        s_boss_reward_bursts[i].active = 0;
}

void misc_boss_reward_bursts_render_in_camera(int32_t cam_x, int32_t cam_y)
{
    for (uint8_t i = 0; i < BOSS_REWARD_BURST_MAX; i++)
    {
        BossRewardBurst *burst = &s_boss_reward_bursts[i];
        if (!burst->active)
            continue;

        int32_t screen_x = burst->x - cam_x;
        int32_t screen_y = burst->y - cam_y;
        int32_t radius = 2 + burst->timer * 2;
        int32_t intensity = 96 - burst->timer * 5;

        if (intensity > 0)
        {
            render_rect_additive_z(
                screen_x - radius, screen_y,
                radius * 2 + 1, 1,
                intensity / 2, intensity, intensity,
                Z_MISC + 1);
            render_rect_additive_z(
                screen_x, screen_y - radius,
                1, radius * 2 + 1,
                intensity / 2, intensity, intensity,
                Z_MISC + 1);
        }

        burst->timer++;
        if (burst->timer >= BOSS_REWARD_BURST_DURATION)
            burst->active = 0;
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
            screen_x + MISC_SIZE > 0 &&
            screen_y < SCREEN_YRES &&
            screen_y + MISC_SIZE > 0)
        {
            render_poly_ft4_z(
                relics_tim,
                screen_x, screen_y,
                MISC_SIZE, MISC_SIZE,
                (uint8_t)(64 + flame->frame * MISC_SIZE), 176,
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

static void misc_render_aura_effect(
    int32_t screen_x,
    int32_t screen_y,
    uint16_t timer,
    uint8_t render_ring)
{
    int32_t center_x = screen_x + 8;
    int32_t center_y = screen_y + 8;

    // TODO Retomar este efecto para el high jump de many
    // int8_t pulse = s_boss_reward_wave[miscObject->boss_reward_timer & 31];
    // uint8_t descending = miscObject->boss_reward_state == MISC_BOSS_REWARD_DESCENDING;
    // int32_t beam_half_width = 14 + (pulse >= 0 ? pulse : -pulse);
    // int32_t beam_bottom = center_y;
    // int32_t intensity = descending ? 80 : 36 + (pulse >= 0 ? pulse * 3 : 0);
    // if (beam_bottom > 0)
    // {
    //     render_rect_additive_z(center_x - beam_half_width, 0, beam_half_width * 2, beam_bottom, 8, 24, 40, Z_MISC + 1);
    //     render_rect_additive_z(center_x - 6, 0,12, beam_bottom, 20, intensity, intensity,Z_MISC + 1);
    //     render_rect_additive_z(center_x - 2, 0, 4, beam_bottom, intensity / 2, intensity, intensity, Z_MISC + 1);
    // }

    // Esto dibuja una cruz en el centro del efecto
    // render_rect_additive_z(center_x - 12, center_y - 2, 24, 4, 20, 64, 96, Z_MISC + 1);
    // render_rect_additive_z(center_x - 2, center_y - 12, 4, 24, 20, 64, 96, Z_MISC + 1);

    for (uint8_t i = 0; i < 4; i++)
    {
        uint16_t phase = (uint16_t)(timer + i * 8);
        int32_t sparkle_x = center_x + s_boss_reward_wave[(phase + i * 5) & 31] * 3;
        int32_t sparkle_y = screen_y + 14 - (int32_t)((phase & 31) / 2);
        render_rect_additive_z(sparkle_x, sparkle_y, 2, 2, 80, 110, 128, Z_MISC + 1);
    }

    // if (render_ring && (timer & 31) < 10)
    // {
    //     int32_t radius = 8 + (timer & 7);
    //     render_rect_additive_z(center_x - radius, center_y - radius, radius * 2, 1, 16, 48, 72, Z_MISC + 1);
    //     render_rect_additive_z(center_x - radius, center_y + radius, radius * 2, 1, 16, 48, 72, Z_MISC + 1);
    //     render_rect_additive_z(center_x - radius, center_y - radius, 1, radius * 2, 16, 48, 72, Z_MISC + 1);
    //     render_rect_additive_z(center_x + radius, center_y - radius, 1, radius * 2, 16, 48, 72, Z_MISC + 1);
    // }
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

    if (relicObject->boss_reward &&
        relicObject->boss_reward_state == MISC_BOSS_REWARD_WAITING)
    {
        return 0;
    }

    int32_t screen_x = (int32_t)relicObject->x - cam_x;
    int32_t screen_y = relicObject->y - cam_y;

    if (relicObject->boss_reward)
    {
        screen_y -= relicObject->offset_y;
    }
    else
    {
        if (relicObject->vertical_direction == 0)
            relicObject->vertical_direction = 1;

        relicObject->current_frame++;
        if (relicObject->current_frame >= RELIC_FRAME_SPEED)
        {
            relicObject->current_frame = 0;
            relicObject->offset_y += relicObject->vertical_direction;

            if (relicObject->offset_y >= RELIC_FLOAT_AMPLITUDE)
            {
                relicObject->offset_y = RELIC_FLOAT_AMPLITUDE;
                relicObject->vertical_direction = -1;
            }
            else if (relicObject->offset_y <= -RELIC_FLOAT_AMPLITUDE)
            {
                relicObject->offset_y = -RELIC_FLOAT_AMPLITUDE;
                relicObject->vertical_direction = 1;
            }
        }
        screen_y -= relicObject->offset_y;

        relicObject->aura_timer++;
        if (relicObject->aura_timer >= RELIC_FRAME_SPEED)
        {
            relicObject->aura_timer = 0;
            relicObject->aura_frame++;

            if (relicObject->aura_frame >= RELIC_AURA_FRAME_COUNT)
                relicObject->aura_frame = 0;
        }
    }

    uint16_t aura_timer = relicObject->boss_reward
        ? relicObject->boss_reward_timer
        : (uint16_t)(relicObject->aura_frame * RELIC_FRAME_SPEED + relicObject->aura_timer);
    uint8_t render_ring = !relicObject->boss_reward || relicObject->boss_reward_state == MISC_BOSS_REWARD_FLOATING;

    misc_render_aura_effect(screen_x, screen_y, aura_timer, render_ring);

    /* Detección de colisión usando aritmética entera pura en coordenadas de mundo */
    int32_t relic_world_y = relicObject->y - relicObject->offset_y;
    if ((!relicObject->boss_reward ||
         relicObject->boss_reward_state == MISC_BOSS_REWARD_FLOATING) &&
        check_collision_box_int(x, y, width, height, relicObject->x, relic_world_y, MISC_SIZE, MISC_SIZE))
    {
        relicObject->active = 0;
        return 1;
    }

    if (screen_x < SCREEN_XRES && screen_x + MISC_SIZE > 0 && screen_y < SCREEN_YRES && screen_y + MISC_SIZE > 0)
    {
        render_sprt(
            relics_tim,
            screen_x,
            screen_y,
            MISC_SIZE, MISC_SIZE,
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
        [3] = {.u = 48, .v = 160},
        [4] = {.u = 0, .v = 176}};

    int32_t sprite_index = (int32_t)miscObject->type - MISC_CANDLE;
    if (sprite_index < 0 || sprite_index >= MISC_SPRITES)
        return 0;

    if (miscObject->boss_reward &&
        miscObject->boss_reward_state == MISC_BOSS_REWARD_WAITING)
        return 0;

    // TODO Este efecto no aplica para todos, en este caso aplica para las velas
    if (miscObject->type == MISC_CANDLE && ++miscObject->current_frame >= 4)
    {
        miscObject->current_frame = 0;
        miscObject->horizontal_direction = miscObject->horizontal_direction ? 0 : 1;
    }

    int32_t screen_x = (int32_t)miscObject->x - cam_x;
    int32_t screen_y = miscObject->y - miscObject->offset_y - cam_y;
    int32_t sprite_screen_x = screen_x;

    if (miscObject->type == MISC_CANDLE && miscObject->horizontal_direction)
        sprite_screen_x--;

    if (miscObject->boss_reward)
    {
        misc_render_aura_effect(
            screen_x,
            screen_y,
            miscObject->boss_reward_timer,
            miscObject->boss_reward_state == MISC_BOSS_REWARD_FLOATING);
    }

    /* Si se pasan dimensiones válidas, comprobar colisión con coordenadas de mundo */
    if (miscObject->type != MISC_CANDLE &&
        width > 0 && height > 0 &&
        (!miscObject->boss_reward ||
         miscObject->boss_reward_state == MISC_BOSS_REWARD_FLOATING))
    {
        int32_t misc_world_y = miscObject->y - miscObject->offset_y;
        if (check_collision_box_int(x, y, width, height, miscObject->x, misc_world_y, MISC_SIZE, MISC_SIZE))
        {
            return 1;
        }
    }

    if (sprite_screen_x < SCREEN_XRES && sprite_screen_x + MISC_SIZE > 0 && screen_y < SCREEN_YRES && screen_y + MISC_SIZE > 0)
    {
        render_poly_ft4_z(
            relics_tim,
            sprite_screen_x, screen_y,
            MISC_SIZE, MISC_SIZE,
            misc_sprites[sprite_index].u,
            misc_sprites[sprite_index].v,
            miscObject->r ? miscObject->r : 128,
            miscObject->g ? miscObject->g : 128,
            miscObject->b ? miscObject->b : 128,
            miscObject->horizontal_direction, 0, Z_MISC);
    }

    return 0;
}

void misc_boss_reward_start(MiscObject *miscObject, int32_t camera_y)
{
    if (!miscObject || !miscObject->boss_reward ||
        miscObject->boss_reward_state != MISC_BOSS_REWARD_WAITING)
    {
        return;
    }

    miscObject->y = camera_y - MISC_SIZE;
    if (miscObject->boss_reward_target_y <= miscObject->y)
        miscObject->boss_reward_target_y = camera_y + 24;
    miscObject->boss_reward_timer = 0;
    miscObject->boss_reward_state = MISC_BOSS_REWARD_DESCENDING;
    miscObject->velocity_y = 0;
    miscObject->falling = 0;
    miscObject->offset_y = 0;
    sfx_boss_drop_start();
}

void misc_update(MiscObject *miscObject, const DynamicLevel *level)
{
    if (miscObject->boss_reward)
    {
        if (miscObject->boss_reward_state == MISC_BOSS_REWARD_DESCENDING)
        {
            miscObject->boss_reward_timer++;
            miscObject->y += BOSS_REWARD_DESCENT_SPEED;
            if (miscObject->y >= miscObject->boss_reward_target_y)
            {
                miscObject->y = miscObject->boss_reward_target_y;
                miscObject->boss_reward_timer = 0;
                miscObject->boss_reward_state = MISC_BOSS_REWARD_FLOATING;
                miscObject->velocity_y = 0;
                miscObject->falling = 0;
            }
        }
        else if (miscObject->boss_reward_state == MISC_BOSS_REWARD_FLOATING)
        {
            miscObject->boss_reward_timer++;

            if (miscObject->boss_reward_timer < BOSS_REWARD_HOVER_DURATION)
            {
                miscObject->offset_y =
                    s_boss_reward_wave[miscObject->boss_reward_timer & 31];
                return;
            }

            miscObject->offset_y = 0;
            miscObject->falling = 1;

            if (miscObject->falling)
            {
                int32_t x = miscObject->x;
                int32_t y = miscObject->y;
                int32_t velocity_x = 0;
                bool grounded = false;

                if (miscObject->velocity_y < MISC_MAX_FALL_SPEED)
                    miscObject->velocity_y += MISC_GRAVITY;

                level_resolve_entity_collision(level, &x, &y, &velocity_x, &miscObject->velocity_y, MISC_SIZE, MISC_SIZE, -1, &grounded);

                miscObject->x = x;
                miscObject->y = y;

                if (grounded)
                {
                    miscObject->velocity_y = 0;
                    miscObject->falling = 0;
                }
            }
        }
        return;
    }

    if (!miscObject->falling)
        return;

    int32_t x = miscObject->x;
    int32_t y = miscObject->y;
    int32_t velocity_x = 0;
    bool grounded = false;

    if (miscObject->velocity_y < MISC_MAX_FALL_SPEED)
        miscObject->velocity_y += MISC_GRAVITY;

    level_resolve_entity_collision(level, &x, &y, &velocity_x, &miscObject->velocity_y, MISC_SIZE, MISC_SIZE, -1, &grounded);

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

void render_health_bar(uint16_t max_hp, uint16_t hp, uint8_t max_mp, uint8_t mp, uint8_t max_stress, uint8_t stress) {
    SPRITE_OBJECT health_bar_sprites[HEALTH_BAR_SPRITES] = {
        [0] = {.u = 64, .v = 128, .w = 24, .h = MISC_SIZE},
        [1] = {.u = 88, .v = 128, .w = 8, .h = MISC_SIZE},
        [2] = {.u = 96, .v = 128, .w = 16, .h = MISC_SIZE}};

    uint16_t x = 8, y = 16, w = 74, h = 4;

    char str_level[6];
    sprintf(str_level, "%d", hp);
    render_text(x + (hp < 10 ? 4 : 0), y + 9, 0, str_level);

    render_rect(x+20, y+4, calculate_percentage(w, max_stress, stress), h, 237, 28, 36);
    if (max_mp) {
        render_rect(x+20, y+9, calculate_percentage(w, max_mp, mp), h, 63, 72, 204);
    }

    // render_text(x, 36, 0, "ST");
    // render_rect(x + 20, 40, w, h, 42, 28, 52);
    // render_rect(
    //     x + 20, 40,
    //     calculate_percentage(w, max_stress, stress),
    //     h,
    //     216, 112, 48);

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