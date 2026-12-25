#pragma once

#include <stdint.h>

uint16_t enemy_spawn_random(void);

int32_t enemy_spawn_choose_x_near_player(
    int32_t many_x,
    int32_t level_w,
    int32_t sprite_w,
    int32_t previous_x);

int32_t enemy_spawn_choose_x_in_view(
    int32_t camera_x,
    int32_t viewport_w,
    int32_t level_w,
    int32_t sprite_w,
    int32_t previous_x);
