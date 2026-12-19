#include "level_config.h"

const LEVEL_WORLD level03_data = {
        .tilename = "TLSTENT", .bgname = {"BGENT1", "BGENT2", "BGENT3", "BGENT4"},
        .enter_door = {
			.x = 28, .y = 111, .rotateu = 0, .open = 0, .active = 1,
			.target_level = 1, .target_room = 4, .target_x = 566, .target_y = 144
		},
        .exit_door = {
			.x = 600, .y = 111, .rotateu = 1, .open = 0, .active = 1,
			.target_x = -1, .target_y = -1
		},
		.level_data = {
			[0] = {
				.width_tiles = 128, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 320, .y = 80, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 960, .y = 80, .r = 128, .g = 128, .b = 128},
                    [2] = {.type = MISC_CANDLE, .active = 1, .x = 1600, .y = 80, .r = 128, .g = 128, .b = 128},
                },
				.enemies = {
                    [0] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 400, .y = 144},
                    [1] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 800, .y = 144},
					[3] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 1200, .y = 144},
					[4] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 1600, .y = 144},
                },
				.skip_border = {
					.wall_right_openings = {
						{ .start = 7, .size = 5, .active = 1 }
					},
					.wall_right_openings_count = 1
				}
			},
			[1] = {
				.width_tiles = 30, .height_tiles = 40, .level_orientation = LEVEL_HORIZONTAL,
				.skip_border = {
					.wall_left_openings = {
						{ .start = 32, .size = 5, .active = 1 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 1, .size = 5, .active = 1 },
					},
					.wall_right_openings_count = 1
				}
			},
			[2] = {
				.width_tiles = 40, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
				.skip_border = {
					.wall_left_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_room = 2, .target_x = 450, .target_y = 48 }
					},
					.wall_left_openings_count = 1,
				}
			}
		},
		.rooms = 3
	};
