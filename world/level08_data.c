#include "level_config.h"

const LEVEL_WORLD level08_data = {
        .tilename = "TLSTCAS", .bgname = {"BGCASTLE"},
        .enter_door = {.x = 28, .y = 272, .rotateu = 0, .open = 0, .active = 1, .target_x = -1, .target_y = -1},
        .exit_door = {.x = 600, .y = 272, .rotateu = 1, .open = 0, .active = 1, .target_x = -1, .target_y = -1},
		.level_data = {
			[0] = {
				.width_tiles = 40, .height_tiles = LEVEL_MAX_HEIGHT, .level_orientation = LEVEL_HORIZONTAL
			}
		},
		.rooms = 1
	};
