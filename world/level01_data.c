#include "level_config.h"
#include "level01.h"

const LEVEL_WORLD level01_data = {
        .tilename = "TLSTEXT",.bgname = {"BGEXT", "BGCVRNG"},
		.level_data = {
			[0] = {
				.width_tiles = 40, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {0},
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 160, .y = 80, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 320, .y = 80, .r = 128, .g = 128, .b = 128},
                    [2] = {.type = MISC_CANDLE, .active = 1, .x = 480, .y = 80, .r = 128, .g = 128, .b = 128}
                },
				.skip_border = {
					.skip_wall_left = 1, .skip_ceiling = 1,
					.wall_right_openings = {
						{ .start = 0, .size = 15, .active = 1, .target_room = 2, .target_x = 34, .target_y = 32 }
					},
					.wall_right_openings_count = 1,
				},
			},
			[1] = {
				.width_tiles = 40, .height_tiles = 25, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 280, .y = 230, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 340, .y = 230, .r = 128, .g = 128, .b = 128}
                },
				.skip_border = {
					.skip_ceiling = 1,
					.wall_left_openings = {
						{ .start = 0, .size = 5, .active = 1, .target_room = 1, .target_x = 600, .target_y = 144 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 0, .size = 5, .active = 1, .target_room = 10, .target_x = 34, .target_y = 144},
						{ .start = 17, .size = 5, .active = 1, .target_room = 3, .target_x = 34, .target_y = 144 }
					},
					.wall_right_openings_count = 2,
                    .floor_openings = {
                        {
                            .start = 2, .size = 5, .active = 0, .target_room = 4, .target_x = 860, .target_y = 16, .progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_DOOR,
                            .activation_enabled = 1, .activation_x = 160, .activation_y = 304, .activation_half_width = 24, .activation_half_height = 24, .required_progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_KEY
                        }
                    },
                    .floor_openings_count = 1
				}
			},
			[2] = {
				.width_tiles = 20, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
                .miscObjects = {
                    [0] = {.type = RELIC_IORI_HIDEOUT_KEY, .x = 256, .y = 140, .vertical_direction = 1, .active = 1, .progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_KEY }
                },
                .enemies = {
                    [0] = { .type = ENEMY_OZIEL, .active = 1, .x = 190, .y = 128 }
                },
				.skip_border = {
					.wall_left_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_room = 2, .target_x = 600, .target_y = 304 }
					},
					.wall_left_openings_count = 1,
				},
			},
            [3] = {
                .width_tiles = 60, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
                .enemies = {
                    [0] = {.type = ENEMY_BAT, .active = 1, .x = 390, .y = 16},
                    [1] = {.type = ENEMY_BAT, .active = 1, .x = 410, .y = 16},
                    [2] = {.type = ENEMY_BAT, .active = 1, .x = 430, .y = 16},
                    [3] = {.type = ENEMY_BAT, .active = 1, .x = 450, .y = 16},
                    [4] = {.type = ENEMY_BAT, .active = 1, .x = 470, .y = 16},
                    [5] = {.type = ENEMY_BAT, .active = 1, .x = 490, .y = 16},
                    [6] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 150, .y = 144},
                    [7] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 550, .y = 144}
                },
                .skip_border = {
                    .ceiling_openings = {
                        { .start = 53, .size = 5, .active = 1, .target_room = 2, .target_x = 120, .target_y = 245}
                    },
                    .ceiling_openings_count = 1,
                    .wall_left_openings = {
                        { .start = 7, .size = 5, .active = 1, .target_room = 5, .target_x = 370, .target_y = 48}
                    },
                    .wall_left_openings_count = 1
                }
            },
            [4] = {
                .width_tiles = 25, .height_tiles = 59, .level_orientation = LEVEL_VERTICAL,
                .background_count = 1, .background_indices = {1},
                .enemies = {
                    [0] = {.type = ENEMY_BAT, .active = 1, .x = 120, .y = 16},
                    [1] = {.type = ENEMY_BAT, .active = 1, .x = 300, .y = 128},
                    [2] = {.type = ENEMY_BAT, .active = 1, .x = 120, .y = 288},
                    [3] = {.type = ENEMY_BAT, .active = 1, .x = 300, .y = 448},
                    [4] = {.type = ENEMY_BAT, .active = 1, .x = 120, .y = 608},
                    [5] = {.type = ENEMY_BAT, .active = 1, .x = 300, .y = 768},
                    [6] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 140, .y = 528},
                    [8] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 140, .y = 848}
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 1, .size = 5, .active = 1, .target_room = 4, .target_x = 12, .target_y = 144 },
                        { .start = 51, .size = 5, .active = 1, .target_room = 6, .target_x = 10, .target_y = 48 }
                    },
                    .wall_right_openings_count = 2
                }
            },
            [5] = {
                .width_tiles = 70, .height_tiles = 30, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
                .enemies = {
                    [0] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 280, .y = 112 },
                    [1] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 790, .y = 192 },
                    [2] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 658, .y = 368 },
                    [3] = { .type = ENEMY_SKELETON, .active = 1, .x = 510, .y = 336 },
                    [4] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 244, .y = 352 },
                    [5] = { .type = ENEMY_BAT, .active = 1, .x = 300, .y = 250 },
                    [6] = { .type = ENEMY_BAT, .active = 1, .x = 176, .y = 250 },
                    [7] = { .type = ENEMY_SKELETON, .active = 1, .x = 578, .y = 96 },
                },
                .skip_border = {
                    .skip_floor = 1,
                    .wall_left_openings = {
                        { .start = 1, .size = 5, .active = 1, .target_room = 5, .target_x = 368, .target_y = 848 },
                        { .start = 22, .size = 5, .active = 1, .target_room = 7, .target_x = 612, .target_y = 544 }
                    },
                    .wall_left_openings_count = 2
                }
            },
            [6] = {
                .width_tiles = 40, .height_tiles = 74, .level_orientation = LEVEL_VERTICAL,
                .background_count = 1, .background_indices = {1},
                .enemies = {
                    [0] = { .type = ENEMY_ZOMBIE, .active = 1, .x = 450, .y = 544 },
                    [1] = { .type = ENEMY_BAT, .active = 1, .x = 390, .y = 16 },
                    [2] = { .type = ENEMY_BAT, .active = 1, .x = 160, .y = 16 },
                    [3] = { .type = ENEMY_SKELETON, .active = 1, .x = 70, .y = 784 },
                    [4] = { .type = ENEMY_SKELETON, .active = 1, .x = 70, .y = 944 },
                    [5] = { .type = ENEMY_SKELETON, .active = 1, .x = 544, .y = 784 },
                    [6] = { .type = ENEMY_SKELETON, .active = 1, .x = 544, .y = 944 },
                    [7] = { .type = ENEMY_FLYING_DEMON, .active = 1, .x = 300, .y = 1000 }
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 32, .size = 5, .active = 1, .target_room = 6, .target_x = 12, .target_y = 384 },
                        { .start = 43, .size = 5, .active = 1, .target_room = 8, .target_x = 16, .target_y = 48 }
                    },
                    .wall_right_openings_count = 2
                }
            },
            [7] = {
                .width_tiles = 128, .height_tiles = 64, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
                .miscObjects = {
                    [0] = {.type = MISC_LIFEUP, .x = 1270, .y = 128, .vertical_direction = 1, .active = 1, .progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_LIFEUP_01}
                },
                .enemies = {
                    [0] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 600, .y = 64 },
                    [1] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 1500, .y = 224 },
                    [2] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 1300, .y = 384 },
                    [3] = { .type = ENEMY_SKELETON_SOLDIER, .active = 1, .x = 500, .y = 416 },
                    [4] = { .type = ENEMY_SKELETON, .active = 1, .x = 600, .y = 656 },
                    [5] = { .type = ENEMY_SKELETON, .active = 1, .x = 1500, .y = 736 },
                    [6] = { .type = ENEMY_SKELETON, .active = 1, .x = 400, .y = 912 },
                    [7] = { .type = ENEMY_SKELETON, .active = 1, .x = 900, .y = 912 },
                    [8] = { .type = ENEMY_SKELETON, .active = 1, .x = 1500, .y = 912 },
                    [9] = { .type = ENEMY_SKELETON, .active = 1, .x = 1440, .y = 112 },
                    [10] = { .type = ENEMY_SKELETON, .active = 1, .x = 1500, .y = 112 },
                    [11] = { .type = ENEMY_SKELETON, .active = 1, .x = 1670, .y = 148 }
                },
                .skip_border = {
                    .wall_left_openings = {
						{ .start = 1, .size = 5, .active = 1, .target_room = 7, .target_x = 610, .target_y = 720 },
						{ .start = 56, .size = 5, .active = 1, .target_room = 9, .target_x = 448, .target_y = 144 }
					},
					.wall_left_openings_count = 2
                }
            },
            [8] = {
                .width_tiles = 30, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
                .miscObjects = {
                    [0] = {.type = RELIC_VAMPIRE_KILLER, .x = 48, .y = 140, .vertical_direction = 1, .active = 1, .progress_id = LEVEL_PROGRESS_VAMPIRE_KILLER}
                },
                .enemies = {
                    [0] = { .type = ENEMY_IORI, .active = 1, .x = 130, .y = 144, .progress_id = LEVEL_PROGRESS_IORI_DEFEATED }
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 7, .size = 5, .active = 1, .target_room = 8, .target_x = 16, .target_y = 928 }
                    },
                    .wall_right_openings_count = 1
                }
            },
			[9] = {
				.width_tiles = 40, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {0},
                .skip_border = {
					.skip_wall_left = 1,
					.skip_ceiling = 1,
					.wall_left_openings = {
						{ .start = 0, .size = 15, .active = 1, .target_room = 2, .target_x = 564, .target_y = 32 }
					},
					.wall_left_openings_count = 1,
                    .wall_right_openings = {
						{
                            .start = 7, .size = 5, .active = 0,
                            .activation_enabled = 1, .activation_x = 550, .activation_y = 144, .activation_half_width = 24, .activation_half_height = 24, .required_progress_id = LEVEL_PROGRESS_VAMPIRE_KILLER, .activation_message = "Only a true Belmont can pass"
                        }
					},
					.wall_right_openings_count = 1,
				},
			}
		},
		.rooms = LEVEL_01_ROOMS
	};
