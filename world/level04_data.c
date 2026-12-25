#include "level_config.h"

const LEVEL_WORLD level04_data = {
    .tilename = "TLSTCVN",.bgname = {"BGCVRN"},
    .level_data = {
        [0] = {
				.width_tiles = 24, .height_tiles = 30, .level_orientation = LEVEL_HORIZONTAL,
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
                    .wall_left_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_level = 3, .target_room = 5, .target_x = 194, .target_y = 256 }
					},
					.wall_left_openings_count = 1,
					.wall_right_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_x = 34, .target_y = 32 }
					},
					.wall_right_openings_count = 1,
				},
        }
    },
    .rooms = 1
};
