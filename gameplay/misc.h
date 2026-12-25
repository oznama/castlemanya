#pragma once

#include <stdint.h>
#include "../helpers/level/level_generator.h"

typedef enum
{
    RELIC_IORI_HIDEOUT_KEY = 1,
    RELIC_VAMPIRE_KILLER = 2,
    RELIC_DOBLE_JUMP = 3,
    RELIC_CROSS = 4,
    RELIC_TAROT_CARD = 5,
    RELIC_HIGH_JUMP = 6,
    MISC_CANDLE = 7,
    MISC_CASH = 8,
    MISC_LIFEUP = 9,
    MISC_POTION = 10,
    MISC_TEA = 11,
} MISC_TYPE;

typedef enum
{
    MISC_BOSS_REWARD_NONE = 0,
    MISC_BOSS_REWARD_WAITING,
    MISC_BOSS_REWARD_DESCENDING,
    MISC_BOSS_REWARD_FLOATING
} MiscBossRewardState;

typedef struct
{
    // Estados iniciales
    MISC_TYPE initial_type;
    int32_t initial_y;
    int32_t velocity_y;
    uint8_t initial_state_saved;
    uint8_t falling;
    uint8_t spawn_pending;
    uint8_t boss_reward;
    MiscBossRewardState boss_reward_state;
    uint16_t boss_reward_timer;
    int32_t boss_reward_target_y;
    uint8_t initial_r;
    uint8_t initial_g;
    uint8_t initial_b;
    // Estados base
    MISC_TYPE type;
    int32_t x; // Posicion en x
    int32_t y; // Posicion en y
    uint8_t r; // Tono red
    uint8_t g; // Tono green
    uint8_t b; // Tono blue
    uint8_t current_frame;
    uint8_t aura_frame;
    uint8_t aura_timer;
    int8_t offset_y;
    int8_t vertical_direction;
    uint8_t horizontal_direction;
    uint8_t active;
    uint8_t value;
    uint16_t progress_id;
    uint16_t id; // ID estable único del objeto
} MiscObject;


void misc_init(void);
void render_health_bar(uint16_t max_hp, uint16_t hp, uint8_t max_mp, uint8_t mp, uint8_t max_stress, uint8_t stress);
uint8_t relic_render_in_camera(MiscObject *relicObject, int32_t cam_x, int32_t cam_y, int32_t x, int32_t y, int32_t width, int32_t height);
int16_t misc_render_in_camera(MiscObject *miscObject, int32_t cam_x, int32_t cam_y, int32_t x, int32_t y, int32_t width, int32_t height);
void misc_update(MiscObject *miscObject, const DynamicLevel *level);
void misc_boss_reward_start(MiscObject *miscObject, int32_t camera_y);
void misc_boss_reward_burst_spawn(int32_t center_x, int32_t center_y);
void misc_boss_reward_bursts_render_in_camera(int32_t cam_x, int32_t cam_y);
void misc_boss_reward_bursts_clear(void);
uint8_t misc_hit_effect_spawn(int32_t center_x, int32_t center_y, uint8_t vampire_killer);
void misc_hit_effects_render_in_camera(int32_t cam_x, int32_t cam_y);
void misc_hit_effects_clear(void);
uint8_t misc_death_flame_spawn(int32_t center_x, int32_t center_y);
void misc_death_flames_render_in_camera(int32_t cam_x, int32_t cam_y);
void misc_death_flames_clear(void);
void misc_render_icon(int32_t x, int32_t y, uint8_t u, uint8_t v, uint8_t width, uint8_t height);