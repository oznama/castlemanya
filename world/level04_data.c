#include "level_config.h"

const LEVEL_WORLD level04_data = {
        .tilename = "TLSTCSHW", .bgname = {"BGCSTHW1", "BGCSTHW2", "BGCSTHW3", "BGCSTHW4"},
        .enter_door = {.x = 28, .y = 111, .rotateu = 0, .open = 0, .active = 1, .target_x = -1, .target_y = -1},
        .exit_door = {.x = 984, .y = 111, .rotateu = 1, .open = 0, .active = 1, .target_x = -1, .target_y = -1},
		.level_data = {
			[0] = {
				.width_tiles = 64, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
			}
		},
		.rooms = 1
	};
