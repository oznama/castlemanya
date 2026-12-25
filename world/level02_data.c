#include "level_config.h"
#include "level02.h"
#include "../gameplay/npc.h"
#include "../gameplay/iori.h"
#include "../gameplay/event_system.h"

const LEVEL_WORLD level02_data = {
        .tilename = "TLSTEXT",.bgname = {"BGCVRNG"},
        .background_color = {.r = 0, .g = 32, .b = 32}, .use_background_color = 1,
		.level_data = {
            [0] = {
                .width_tiles = 60, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 160, .y = 80, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 320, .y = 80, .r = 128, .g = 128, .b = 128},
                    [2] = {.type = MISC_CANDLE, .active = 1, .x = 480, .y = 80, .r = 128, .g = 128, .b = 128},
                    [3] = {
                        .id = ENTITY_ID_L2_R1_POTION,
                        .type = MISC_POTION,
                        .active = 0,
                        .x = 440,
                        .y = 176,
                        .value = 50,
                        .progress_id = LEVEL_PROGRESS_L2_R1_POTION_COLLECTED
                    }
                },
                .enemies = {
                    [0] = {.id = ENTITY_ID_L2_R1_BAT_1, .type = ENEMY_BAT, .active = 1, .x = 390, .y = 16},
                    [1] = {.id = ENTITY_ID_L2_R1_BAT_2, .type = ENEMY_BAT, .active = 1, .x = 410, .y = 16},
                    [2] = {.id = ENTITY_ID_L2_R1_BAT_3, .type = ENEMY_BAT, .active = 1, .x = 430, .y = 16},
                    [3] = {.id = ENTITY_ID_L2_R1_BAT_4, .type = ENEMY_BAT, .active = 1, .x = 450, .y = 16},
                    [4] = {.id = ENTITY_ID_L2_R1_BAT_5, .type = ENEMY_BAT, .active = 1, .x = 470, .y = 16},
                    [5] = {.id = ENTITY_ID_L2_R1_BAT_6, .type = ENEMY_BAT, .active = 1, .x = 490, .y = 16},
                    [6] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 150, .y = 144},
                    [7] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 550, .y = 144}
                },
                .skip_border = {
                    .ceiling_openings = {
                        { .start = 53, .size = 5, .active = 1, .target_level = 1, .target_room = 2, .target_x = 120, .target_y = 245}
                    },
                    .ceiling_openings_count = 1,
                    .wall_left_openings = {
                        { .start = 7, .size = 5, .active = 1, .target_room = 2, .target_x = 370, .target_y = 48}
                    },
                    .wall_left_openings_count = 1
                }
            },
            [1] = {
                .width_tiles = 25, .height_tiles = 59, .level_orientation = LEVEL_VERTICAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 304, .y = 816, .r = 128, .g = 128, .b = 128}
                },
                .enemies = {
                    [0] = {.type = ENEMY_BAT, .active = 1, .x = 120, .y = 16},
                    [1] = {.type = ENEMY_BAT, .active = 1, .x = 300, .y = 128},
                    [2] = {.type = ENEMY_BAT, .active = 1, .x = 120, .y = 288},
                    [3] = {.type = ENEMY_BAT, .active = 1, .x = 300, .y = 448},
                    [4] = {.type = ENEMY_BAT, .active = 1, .x = 120, .y = 608},
                    [5] = {.type = ENEMY_BAT, .active = 1, .x = 300, .y = 768},
                    [6] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 140, .y = 512},
                    [8] = {.type = ENEMY_ZOMBIE, .active = 1, .x = 140, .y = 832}
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 1, .size = 5, .active = 1, .target_room = 1, .target_x = 12, .target_y = 144 },
                        { .start = 51, .size = 5, .active = 1, .target_room = 3, .target_x = 10, .target_y = 48 }
                    },
                    .wall_right_openings_count = 2
                }
            },
            [2] = {
                .width_tiles = 70, .height_tiles = 30, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 80, .y = 352, .r = 128, .g = 128, .b = 128}
                },
                .enemies = {
                    [0] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 280, .y = 96 },
                    [1] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 790, .y = 176 },
                    [2] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 658, .y = 352 },
                    [3] = { .type = ENEMY_SKELETON, .active = 1, .x = 510, .y = 336 },
                    [4] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 244, .y = 336 },
                    [5] = { .type = ENEMY_BAT, .active = 1, .x = 300, .y = 250 },
                    [6] = { .type = ENEMY_BAT, .active = 1, .x = 176, .y = 250 },
                    [7] = { .type = ENEMY_SKELETON, .active = 1, .x = 578, .y = 96 },
                },
                .skip_border = {
                    .skip_floor = 1,
                    .wall_left_openings = {
                        { .start = 1, .size = 5, .active = 1, .target_room = 2, .target_x = 368, .target_y = 848 },
                        { .start = 22, .size = 5, .active = 1, .target_room = 4, .target_x = 612, .target_y = 544 }
                    },
                    .wall_left_openings_count = 2
                }
            },
            [3] = {
                .width_tiles = 40, .height_tiles = 74, .level_orientation = LEVEL_VERTICAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 544, .y = 1056, .r = 128, .g = 128, .b = 128},
                },
                .enemies = {
                    [0] = { .type = ENEMY_ZOMBIE, .active = 1, .x = 450, .y = 544 },
                    [1] = { .type = ENEMY_BAT, .active = 1, .x = 390, .y = 16 },
                    [2] = { .type = ENEMY_BAT, .active = 1, .x = 160, .y = 16 },
                    [3] = { .type = ENEMY_SKELETON, .active = 1, .x = 70, .y = 784 },
                    [4] = { .type = ENEMY_SKELETON, .active = 1, .x = 70, .y = 944 },
                    [5] = { .type = ENEMY_SKELETON, .active = 1, .x = 544, .y = 784 },
                    [6] = { .type = ENEMY_SKELETON, .active = 1, .x = 544, .y = 944 }
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 32, .size = 5, .active = 1, .target_room = 3, .target_x = 12, .target_y = 384 },
                        { .start = 43, .size = 5, .active = 1, .target_room = 5, .target_x = 16, .target_y = 48 }
                    },
                    .wall_right_openings_count = 2
                }
            },
            [4] = {
                .width_tiles = 128, .height_tiles = 64, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 80, .y = 896, .r = 128, .g = 128, .b = 128},
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 80, .y = 896, .r = 128, .g = 128, .b = 128},
                    [2] = {
                        .type = MISC_LIFEUP,
                        .active = 1,
                        .x = 1270,
                        .y = 128,
                        .progress_id = LEVEL_PROGRESS_L2_R5_LIFEUP_COLLECTED
                    }
                },
                .enemies = {
                    [0] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 400, .y = 48 },
                    [1] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 1500, .y = 208 },
                    [2] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 1300, .y = 368 },
                    [3] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 500, .y = 400 },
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
						{ .start = 1, .size = 5, .active = 1, .target_room = 4, .target_x = 610, .target_y = 720 },
						{ .start = 56, .size = 5, .active = 1, .target_room = 6, .target_x = 336, .target_y = 80 }
					},
					.wall_left_openings_count = 2
                }
            },
            [5] = {
                .width_tiles = 24, .height_tiles = 45, .level_orientation = LEVEL_VERTICAL,
                .miscObjects = {
                    [0] = {.type = MISC_CANDLE, .active = 1, .x = 80, .y = 592, .r = 128, .g = 128, .b = 128},
                    [1] = {
                        .id = ENTITY_ID_L2_R6_POTION,
                        .type = MISC_POTION,
                        .active = 0,
                        .value = 50,
                        .progress_id = LEVEL_PROGRESS_L2_R6_POTION_COLLECTED
                    }
                },
                .enemies = {
                    [0] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 310, .y = 144 },
                    [1] = { .type = ENEMY_BLOODY_ZOMBIE, .active = 1, .x = 310, .y = 304 },
                    [2] = { .id = ENTITY_ID_L2_R6_FLYING_DEMON, .type = ENEMY_FLYING_DEMON, .active = 1, .x = 60, .y = 520 }
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 1, .size = 5, .active = 1, .target_room = 5, .target_x = 16, .target_y = 928 }
                    },
                    .wall_right_openings_count = 1,
                    .wall_left_openings = {
                        { .start = 37, .size = 5, .active = 1, .target_room = 7, .target_x = 410, .target_y = 144 }
                    },
                    .wall_left_openings_count = 1
                }
            },
            [6] = {
                .width_tiles = 30, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {
                        .id = ENTITY_ID_L2_R7_LIFEUP,
                        .type = MISC_LIFEUP,
                        .active = 0,
                        .boss_reward = 1,
                        .progress_id = LEVEL_PROGRESS_L2_R7_LIFEUP_COLLECTED
                    },
                },
                .enemies = {
                    [0] = {
                        .id = ENTITY_ID_L2_R6_IORI,
                        .type = ENEMY_IORI,
                        .active = 1,
                        .x = 130,
                        .y = 144,
                        .progress_id = LEVEL_PROGRESS_IORI_DEFEATED,
                        .conversation_id = NPC_DIALOG_IORI_INTRO,
                        .conversation_portrait_id = NPC_PORTRAIT_IORI,
                        .conversation_trigger = ENEMY_CONVERSATION_AUTO,
                        .conversation_range_x = 96,
                        .conversation_start_state = IORI_STATE_WAIT_DIALOG,
                        .conversation_end_state = IORI_STATE_THINKING,
                        .conversation_repeatable = 0
                    }
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 7, .size = 5, .active = 1, .target_room = 6, .target_x = 16, .target_y = 928, .progress_id = LEVEL_PROGRESS_L2_R6_RIGHT_OPENING_STATE }
                    },
                    .wall_right_openings_count = 1,
                    .wall_left_openings = {
                        { .start = 7, .size = 5, .active = 1, .target_room = 8, .target_x = 288, .target_y = 144, .progress_id = LEVEL_PROGRESS_L2_R6_LEFT_OPENING_STATE }
                    },
                    .wall_left_openings_count = 1
                }
            },
            [7] = {
                .width_tiles = 20, .height_tiles = 15, .level_orientation = LEVEL_HORIZONTAL,
                .miscObjects = {
                    [0] = {
                        .id = ENTITY_ID_RELIQ_VAMPIRE_KILLER,
                        .type = RELIC_VAMPIRE_KILLER,
                        .x = 48,
                        .y = 135,
                        .vertical_direction = 1,
                        .active = 1,
                        .progress_id = LEVEL_PROGRESS_VAMPIRE_KILLER
                    },
                    [1] = {.type = MISC_CANDLE, .active = 1, .x = 224, .y = 112, .r = 128, .g = 128, .b = 128}
                },
                .skip_border = {
                    .wall_right_openings = {
                        { .start = 7, .size = 5, .active = 1, .target_room = 7, .target_x = 50, .target_y = 144 }
                    },
                    .wall_right_openings_count = 1
                }
            }
		},
		.rooms = LEVEL_02_ROOMS
	};
