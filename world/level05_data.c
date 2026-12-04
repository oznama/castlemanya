#include "level_config.h"

const LEVEL_WORLD level05_data = {
        .tilename = "TLSTCLD", .bgname = {"BGCOLD"},
		.level_data = {
			[0] = {
				.width_tiles = 40, .height_tiles = 25, .level_orientation = LEVEL_HORIZONTAL, .skip_border = {.skip_wall_left = 1, .skip_wall_rigth = 1, .skip_ceiling = 1}
			}
		},
		.rooms = 1
	};
