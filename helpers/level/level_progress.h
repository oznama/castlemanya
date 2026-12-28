#pragma once

#include <stdint.h>

#define LEVELS_COUNT 8
#define LEVEL_MAX_ROOMS 10
#define LEVEL_PROGRESS_MAX_ID 4095
#define LEVEL_PROGRESS_FLAG_BYTES ((LEVEL_PROGRESS_MAX_ID + 8) / 8)

typedef enum
{
    LEVEL_PROGRESS_ID_NONE = 0,
    LEVEL_PROGRESS_IORI_HIDEOUT_KEY = 1,
    LEVEL_PROGRESS_IORI_HIDEOUT_DOOR = 2,
    LEVEL_PROGRESS_IORI_DEFEATED = 3,
    LEVEL_PROGRESS_VAMPIRE_KILLER = 4,
    LEVEL_PROGRESS_L2_R5_LIFEUP_COLLECTED = 5,
    LEVEL_PROGRESS_OZIEL_HIDDEN = 6,
    LEVEL_PROGRESS_L2_R1_POTION_UNLOCKED = 7,
    LEVEL_PROGRESS_L2_R1_POTION_COLLECTED = 8,
    LEVEL_PROGRESS_OZIEL_VISIBLE = 9,
    LEVEL_PROGRESS_OZIEL_DIALOG_01_READ = 10,
    LEVEL_PROGRESS_OZIEL_DIALOG_02_READ = 11,
    LEVEL_PROGRESS_OZIEL_DIALOG_03_READ = 12,
    LEVEL_PROGRESS_OZIEL_DIALOG_04_READ = 13,
    LEVEL_PROGRESS_OZIEL_DIALOG_05_READ = 14,
    LEVEL_PROGRESS_IORI_HIDEOUT_KEY_REVEALED = 15,
    LEVEL_PROGRESS_L2_R6_LEFT_OPENING_STATE = 16,
    LEVEL_PROGRESS_L2_R6_RIGHT_OPENING_STATE = 17,
    LEVEL_PROGRESS_L2_R6_POTION_UNLOCKED = 18,
    LEVEL_PROGRESS_L2_R6_POTION_COLLECTED = 19,
    LEVEL_PROGRESS_L2_R7_LIFEUP_COLLECTED = 20,
    LEVEL_PROGRESS_DOUBLE_JUMP = 21,
    LEVEL_PROGRESS_HIGH_JUMP = 22,
    LEVEL_PROGRESS_L1_R4_BELMONT_DOOR_OPEN = 23,
} LevelProgressId;

typedef struct
{
    uint8_t flags[LEVEL_PROGRESS_FLAG_BYTES];
} LevelProgress;

static inline uint8_t level_progress_has(const LevelProgress *prog, uint16_t progress_id)
{
    if (!prog || progress_id == LEVEL_PROGRESS_ID_NONE || progress_id > LEVEL_PROGRESS_MAX_ID)
        return 0;

    return (prog->flags[progress_id >> 3] & (uint8_t)(1u << (progress_id & 7))) != 0;
}

static inline void level_progress_set(LevelProgress *prog, uint16_t progress_id)
{
    if (!prog || progress_id == LEVEL_PROGRESS_ID_NONE || progress_id > LEVEL_PROGRESS_MAX_ID)
        return;

    prog->flags[progress_id >> 3] |= (uint8_t)(1u << (progress_id & 7));
}

static inline void level_progress_clear(LevelProgress *prog, uint16_t progress_id)
{
    if (!prog || progress_id == LEVEL_PROGRESS_ID_NONE || progress_id > LEVEL_PROGRESS_MAX_ID)
        return;

    prog->flags[progress_id >> 3] &= (uint8_t)~(1u << (progress_id & 7));
}
