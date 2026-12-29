#include "level_config.h"

#include "../gameplay/event_system.h"

const LEVEL_WORLD level03_data = {
        .tilename = "TLSTENT", .bgname = {"BGENTGRD", "BGENT", "BGCSTWLL"},
		.background_color = {.r = 8, .g = 25, .b = 51}, .use_background_color = 1,
        .exit_door = {
			.x = 176, .y = 224, .open = 0, .active = 1, .rotateu = 0, .target_x = 512, .target_y = 144
		},
		.level_data = {
			[0] = {
				.width_tiles = 30, .height_tiles = 30, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {0},
				.enemies = {
                    [0] = {.type = ENEMY_AXE_LORD_BLUE, .active = 1, .x = 300, .y = 384}
                },
				.skip_border = {
					.skip_floor = 1,
					.wall_left_openings = {
						{ .start = 22, .size = 5, .active = 1, .target_level = 1, .target_room = 4, .target_x = 582, .target_y = 144 }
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
				.miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 140, .y = 450, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 260, .y = 250, .r = 128, .g = 128, .b = 128},
                    [2] = {.type = MISC_CANDLE, .active = 1, .x = 624, .y = 752, .r = 128, .g = 128, .b = 128},
					[3] = {.type = MISC_CANDLE, .active = 1, .x = 540, .y = 90, .r = 128, .g = 128, .b = 128}
                },
				.skip_border = {
					.skip_floor = 1,
					.wall_left_openings = {
						{ .start = 30, .size = 5, .active = 1, .target_room = 2, .target_x = 1980, .target_y = 144 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 4, .size = 5, .active = 1, .target_room = 4, .target_x = 32, .target_y = 336},
						{ .start = 46, .size = 5, .active = 1, .target_room = 5, .target_x = 20, .target_y = 112 },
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
				.width_tiles = 34, .height_tiles = 27, .level_orientation = LEVEL_HORIZONTAL,
				.background_count = 1, .background_indices = {0},
				.miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 80, .y = 304, .r = 128, .g = 128, .b = 128}
                },
                // .background_layout = BACKGROUND_LAYOUT_VERTICAL_ALTERNATE,
				.skip_border = {
					.skip_floor = 1,
					.wall_left_openings = {
						{ .start = 19, .size = 5, .active = 1, .target_room = 3, .target_x = 680, .target_y = 96 }
					},
					.wall_left_openings_count = 1,
				},
				// .miscObjects = {
                //     [0] = {
                //         .id = ENTITY_ID_RELIQ_DOBLE_JUMP,
                //         .type = RELIC_DOBLE_JUMP,
                //         .x = 352,
                //         .y = 320,
                //         .active = 1,
                //         .progress_id = LEVEL_PROGRESS_DOUBLE_JUMP,
                //     },
				// 	[1] = {
                //         .id = ENTITY_ID_RELIQ_HIGH_JUMP,
                //         .type = RELIC_HIGH_JUMP,
                //         .x = 360,
                //         .y = 390,
                //         .active = 1,
                //         .progress_id = LEVEL_PROGRESS_HIGH_JUMP,
                //     }
                // },
				.enemies = {
					[0] = {.type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 394, .y = 64},
					[1] = {.type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 66, .y = 80},
					[2] = {.type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 462, .y = 256},
                },
			},
			[4] = {
				.width_tiles = 26, .height_tiles = 24, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {2},
				.miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 130, .y = 80, .r = 128, .g = 128, .b = 128}
                },
				.skip_border = {
					.skip_floor = 1,
					.wall_left_openings = {
						{ .start = 5, .size = 5, .active = 1, .target_room = 3, .target_x = 680, .target_y = 768 }
					},
					.wall_left_openings_count = 1,
				}
			}
		},
		.rooms = 5
	};
