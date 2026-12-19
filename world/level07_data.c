#include "level07.h"
#include "level_config.h"

const LEVEL_WORLD level07_data = {
        .tilename = "TLSTGRN", .bgname = {"BGGROUND"},
		.exit_door = {.x = 442, .y = 80, .rotateu = 1, .open = 0, .active = 1, .target_x = -1, .target_y = -1},
		.level_data = {
			[0] = {
				.width_tiles = 40, .height_tiles = 25, .level_orientation = LEVEL_HORIZONTAL,
				.skip_border = {
					.skip_wall_left = 1, .skip_wall_rigth = 1, .skip_ceiling = 1,
					.floor_openings = {
						{ .start = 7, .size = 6, .active = 1 },
						{ .start = 20, .size = 6, .active = 1 }
					},
					.floor_openings_count = 2
				}
			},
            [1] = {
				.width_tiles = 30, .height_tiles = LEVEL_MAX_WIDTH, .level_orientation = LEVEL_VERTICAL,
				.skip_border = {
					.wall_left_openings = {
						{ .start = 120, .size = 5, .active = 1 }
					},
					.wall_left_openings_count = 1,
				}
			}
		},
		.rooms = LEVEL_07_ROOMS
	};
