#include "enemy_spawn.h"

#define ENEMY_RESPAWN_MIN_OFFSET 64
#define ENEMY_RESPAWN_OFFSET_RANGE 80
#define ENEMY_RESPAWN_SCREEN_MARGIN 16

static uint32_t s_spawn_rand_seed = 12345;

uint16_t enemy_spawn_random(void)
{
    s_spawn_rand_seed =
        s_spawn_rand_seed * 1103515245 + 12345;

    return (uint16_t)(
        (s_spawn_rand_seed >> 16) & 0x7FFF);
}

int32_t enemy_spawn_choose_x_near_player(
    int32_t many_x,
    int32_t level_w,
    int32_t sprite_w,
    int32_t previous_x)
{
    int32_t offset =
        ENEMY_RESPAWN_MIN_OFFSET +
        (int32_t)(
            enemy_spawn_random() %
            ENEMY_RESPAWN_OFFSET_RANGE);
    int32_t candidate_right = many_x + offset;
    int32_t candidate_left = many_x - offset;
    int32_t chosen_x = (enemy_spawn_random() & 1)
        ? candidate_right
        : candidate_left;
    int32_t min_x = ENEMY_RESPAWN_SCREEN_MARGIN;
    int32_t max_x =
        level_w - sprite_w - ENEMY_RESPAWN_SCREEN_MARGIN;

    if (max_x < min_x)
        max_x = min_x;

    if (chosen_x < min_x)
    {
        chosen_x = candidate_right > min_x
            ? candidate_right
            : min_x;
    }
    else if (chosen_x > max_x)
    {
        chosen_x = candidate_left < max_x
            ? candidate_left
            : max_x;
    }

    if (chosen_x < min_x)
        chosen_x = min_x;
    else if (chosen_x > max_x)
        chosen_x = max_x;

    if (chosen_x == previous_x && max_x > min_x)
    {
        if (chosen_x + ENEMY_RESPAWN_MIN_OFFSET <= max_x)
            chosen_x += ENEMY_RESPAWN_MIN_OFFSET;
        else
            chosen_x = chosen_x - ENEMY_RESPAWN_MIN_OFFSET;

        if (chosen_x < min_x)
            chosen_x = min_x;
    }

    return chosen_x;
}

int32_t enemy_spawn_choose_x_in_view(
    int32_t camera_x,
    int32_t viewport_w,
    int32_t level_w,
    int32_t sprite_w,
    int32_t previous_x)
{
    int32_t min_x = camera_x;
    int32_t max_x = camera_x + viewport_w - sprite_w;

    if (min_x < 0)
        min_x = 0;
    if (max_x > level_w - sprite_w)
        max_x = level_w - sprite_w;
    if (max_x < min_x)
        max_x = min_x;

    int32_t span = max_x - min_x + 1;
    int32_t chosen_x = min_x;

    if (span > 0)
        chosen_x += (int32_t)(enemy_spawn_random() % (uint16_t)span);

    if (chosen_x == previous_x && max_x > min_x)
    {
        chosen_x += sprite_w;
        if (chosen_x > max_x)
            chosen_x = min_x;
    }

    return chosen_x;
}
