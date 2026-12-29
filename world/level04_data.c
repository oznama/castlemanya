#include "level_config.h"

#include "../gameplay/event_system.h"

const LEVEL_WORLD level04_data = {
    .tilename = "TLSTCVN",.bgname = {"BGCVRN"},
    .enter_door = {
        .x = 528, .y = 112, .active = 1, .rotateu = 1, .target_x = 194, .target_y = 256
    },
    .level_data = {
        [0] = {
				.width_tiles = 34, .height_tiles = 33, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 160, .y = 80, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 320, .y = 80, .r = 128, .g = 128, .b = 128},
                    [2] = {.type = MISC_CANDLE, .active = 1, .x = 480, .y = 80, .r = 128, .g = 128, .b = 128},
                    [3] = {.type = MISC_CANDLE, .active = 1, .x = 80, .y = 352, .r = 128, .g = 128, .b = 128},
                    [4] = {.type = MISC_CANDLE, .active = 1, .x = 288, .y = 352, .r = 128, .g = 128, .b = 128}
                },
				.skip_border = {
                    .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
					.wall_right_openings = {
                        { .start = 27, .size = 5, .active = 1, .target_room = 2, .target_x = 32, .target_y = 272 }
					},
					.wall_right_openings_count = 1,
				},
        },
        [1] = {
            .width_tiles = 72, .height_tiles = 24, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 17, .size = 5, .active = 1, .target_room = 1, .target_x = 496, .target_y = 432 }
                },
                .wall_left_openings_count = 1,
                .wall_right_openings = {
                    { .start = 10, .size = 5, .active = 1, .target_room = 3, .target_x = 32, .target_y = 272 }
                },
                .wall_right_openings_count = 1
            }
        },
        [2] = {
            .width_tiles = 80, .height_tiles = 26, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 17, .size = 5, .active = 1, .target_room = 2, .target_x = 1104, .target_y = 160 }
                },
                .wall_left_openings_count = 1,
                .wall_right_openings = {
                    { .start = 12, .size = 5, .active = 1, .target_room = 4, .target_x = 32, .target_y = 672 }
                },
                .wall_right_openings_count = 1
            }
        },
        [3] = {
            .width_tiles = 38, .height_tiles = 56, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 42, .size = 5, .active = 1, .target_room = 3, .target_x = 1232, .target_y = 192 }
                },
                .wall_left_openings_count = 1,
                .wall_right_openings = {
                    { .start = 10, .size = 5, .active = 1, .target_room = 7, .target_x = 32, .target_y = 240 },
                    { .start = 37, .size = 5, .active = 1, .target_room = 5, .target_x = 32, .target_y = 224 }
                },
                .wall_right_openings_count = 2
            }
        },
        [4] = {
            .width_tiles = 64, .height_tiles = 24, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 14, .size = 5, .active = 1, .target_room = 4, .target_x = 560, .target_y = 592 }
                },
                .wall_left_openings_count = 1,
                .wall_right_openings = {
                    { .start = 12, .size = 5, .active = 1, .target_room = 6, .target_x = 32, .target_y = 256 }
                },
                .wall_right_openings_count = 1
            }
        },
        [5] = {
            .width_tiles = 32, .height_tiles = 22, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 16, .size = 5, .active = 1, .target_room = 5, .target_x = 976, .target_y = 192 }
                },
                .wall_left_openings_count = 1
            }
        },
        [6] = {
            .width_tiles = 76, .height_tiles = 25, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 15, .size = 5, .active = 1, .target_room = 4, .target_x = 560, .target_y = 176 }
                },
                .wall_left_openings_count = 1,
                .wall_right_openings = {
                    { .start = 14, .size = 5, .active = 1, .target_room = 8, .target_x = 32, .target_y = 288 }
                },
                .wall_right_openings_count = 1
            }
        },
        [7] = {
            .width_tiles = 88, .height_tiles = 27, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .wall_left_openings = {
                    { .start = 18, .size = 5, .active = 1, .target_room = 7, .target_x = 1168, .target_y = 224 }
                },
                .wall_left_openings_count = 1,
                .wall_right_openings = {
                    { .start = 16, .size = 5, .active = 1, .target_room = 9, .target_x = 32, .target_y = 272 }
                },
                .wall_right_openings_count = 1
            }
        },
        [8] = {
            .width_tiles = 96, .height_tiles = 24, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .ceiling_openings = {
                    { .start = 90, .size = 5, .active = 1, .target_room = 10, .target_x = 240, .target_y = 336 }
                },
                .ceiling_openings_count = 1,
                .wall_left_openings = {
                    { .start = 17, .size = 5, .active = 1, .target_room = 8, .target_x = 1360, .target_y = 256 }
                },
                .wall_left_openings_count = 1
            }
        },
        [9] = {
            .width_tiles = 44, .height_tiles = 24, .level_orientation = LEVEL_HORIZONTAL,
            .background_count = 1, .background_indices = {0}, .background_layout = BACKGROUND_LAYOUT_VERTICAL_MOSAIC,
            .skip_border = {
                .skip_ceiling = 1, .skip_floor = 1, .skip_wall_left = 1, .skip_wall_rigth = 1,
                .floor_openings = {
                    { .start = 15, .size = 6, .active = 1, .target_room = 9, .target_x = 1440, .target_y = 16 }
                },
                .floor_openings_count = 1,
                .wall_left_openings = {
                    { .start = 14, .size = 5, .active = 1, .target_level = 5, .target_room = 1, .target_x = 32, .target_y = 160 }
                },
                .wall_left_openings_count = 1
            }
        }
    },
    .rooms = 10
};
