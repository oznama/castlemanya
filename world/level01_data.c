#include "level_config.h"
#include "level01.h"
#include "../gameplay/npc.h"
#include "../gameplay/oziel.h"
#include "../gameplay/event_system.h"

const LEVEL_WORLD level01_data = {
        .tilename = "TLSTEXT",.bgname = {"BGEXT", "BGCVRNG"},
		.background_color = {.r = 0, .g = 32, .b = 32}, .use_background_color = 1,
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
                .background_layout = BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC_VERTICAL_IMAGES,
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
						{ .start = 0, .size = 5, .active = 1, .target_room = 4, .target_x = 34, .target_y = 144},
						{ .start = 17, .size = 5, .active = 1, .target_room = 3, .target_x = 34, .target_y = 144 }
					},
					.wall_right_openings_count = 2,
                    .floor_openings = {
                        [0] = {
                            .start = 2, .size = 5, .active = 0, .target_level = 2, .target_room = 1, .target_x = 860, .target_y = 16, .progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_DOOR,
                            .activation_enabled = 1, .activation_x = 110, .activation_y = 304, .activation_half_width = 24, .activation_half_height = 24, .required_progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_KEY
                        }
                    },
                    .floor_openings_count = 1
				}
			},
			[2] = {
				.width_tiles = 20, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {1},
				.miscObjects = {
                    [0] = {
						.id = ENTITY_ID_L1_R3_IORI_HIDEOUT_KEY,
						.type = RELIC_IORI_HIDEOUT_KEY,
						.x = 250,
						.y = 140,
						.vertical_direction = 1,
						.active = 0,
						.progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_KEY
					}
                },
                .enemies = {
                    [0] = {
						.id = ENTITY_ID_L1_R3_OZIEL,
						.type = ENEMY_OZIEL,
						.active = 0,
						.x = 190,
						.y = 128,
						.conversation_id = NPC_DIALOG_OZIEL_01,
						.conversation_portrait_id = NPC_PORTRAIT_OZIEL,
						.conversation_trigger = ENEMY_CONVERSATION_MANUAL,
						.conversation_range_x = 32,
						.conversation_start_state = OZIEL_STATE_TALK,
						.conversation_end_state = OZIEL_STATE_IDLE,
						.conversation_repeatable = 1
					}
                },
				.skip_border = {
					.wall_left_openings = {
						{ .start = 7, .size = 5, .active = 1, .target_room = 2, .target_x = 600, .target_y = 304 }
					},
					.wall_left_openings_count = 1,
				},
			},
			[3] = {
				.width_tiles = 40, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .background_count = 1, .background_indices = {0},
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 160, .y = 80, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 320, .y = 80, .r = 128, .g = 128, .b = 128}
                },
				.skip_border = {
					.skip_wall_left = 1,
					.skip_ceiling = 1,
					.wall_left_openings = {
						{ .start = 0, .size = 15, .active = 1, .target_room = 2, .target_x = 564, .target_y = 32 }
					},
					.wall_left_openings_count = 1,
                    .wall_right_openings = {
						[0] = {
                            .id = OPENING_ID_L1_R4_BELMONT,
                            .start = 7, .size = 5, .active = 0, .target_level = 3, .target_room = 1, .target_x = 49, .target_y = 384,
                            .progress_id = LEVEL_PROGRESS_L1_R4_BELMONT_DOOR_OPEN,
                            .activation_enabled = 1, .activation_x = 550, .activation_y = 144, .activation_half_width = 24, .activation_half_height = 24, .required_progress_id = LEVEL_PROGRESS_VAMPIRE_KILLER, .activation_message = "Solo Belmonts pueden pasar"
                        }
					},
					.wall_right_openings_count = 1,
				},
			}
		},
		.rooms = LEVEL_01_ROOMS
	};
