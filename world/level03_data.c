#include "level_config.h"

const LEVEL_WORLD level03_data = {
        .tilename = "TLSTENT", .bgname = {"BGENTGRD", "BGENT", "BGCSTWLL"},
        .exit_door = {
			.x = 600, .y = 111, .rotateu = 1, .open = 0, .active = 1,
			.target_x = -1, .target_y = -1
		},
		.level_data = {
			[0] = {
				.width_tiles = 30, .height_tiles = 30, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {0},
				.skip_border = {
					.skip_floor = 1,
					.wall_left_openings = {
						{ .start = 22, .size = 5, .active = 1, .target_level = 1, .target_room = 4, .target_x = 600, .target_y = 144 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 22, .size = 5, .active = 1 }
					},
					.wall_right_openings_count = 1
				}
			},
			[1] = {
				.width_tiles = 128, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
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
					.wall_left_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_room = 1, .target_x = 406, .target_y = 384 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_room = 3, .target_x = 20, .target_y = 512 }
					},
					.wall_right_openings_count = 1
				}
			},
			[2] = {
				.width_tiles = 45, .height_tiles = 55, .level_orientation = LEVEL_HORIZONTAL,
				.background_count = 1, .background_indices = {2},
				.background_color = {.r = 16, .g = 48, .b = 97}, .use_background_color = 1,
				.skip_border = {
					.skip_floor = 1,
					.wall_left_openings = {
						{ .start = 30, .size = 5, .active = 1, .target_room = 2, .target_x = 1980, .target_y = 114 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 4, .size = 5, .active = 1 },
						{ .start = 46, .size = 5, .active = 1 },
					},
					.wall_right_openings_count = 2
				},
				.enemies = {
					[0] = {.type = ENEMY_SOLDIER_LANCE, .active = 1, .x = 350, .y = 96},
					[1] = {.type = ENEMY_SOLDIER_LANCE, .active = 1, .x = 350, .y = 288},
                    [2] = {.type = ENEMY_MERMAN, .active = 1, .x = 100, .y = 832},
                    [3] = {.type = ENEMY_MERMAN, .active = 1, .x = 200, .y = 832},
					[4] = {.type = ENEMY_MERMAN, .active = 1, .x = 300, .y = 832},
                },
			},
			[3] = {
				.width_tiles = 40, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_layout = BACKGROUND_LAYOUT_VERTICAL_ALTERNATE,
				.skip_border = {
					.wall_left_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_room = 2, .target_x = 450, .target_y = 48 }
					},
					.wall_left_openings_count = 1,
				}
			}
		},
		.rooms = 4
	};
