#include "level03.h"

void level_03_builder(uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme)
{

    // if (currentRoom > LEVEL_01_ROOMS) {
    //     return;
    // }

    // for(int i = 1; i<=LEVEL_01_ROOMS; i++) {
    //     if ( i == currentRoom ) {

    //     }
    // }

    switch (currentRoom)
    {
        case 1:
            level_add_wall(level, 2, level->height - 3, level->width - 2, 3, theme->filled_tile, 0, theme->hillf_tile, 0, theme->hillb_tile);
            break;
        case 2:
            break;
        case 3: // 45 x 60

            level_add_wall(level, 10, level->height - 46, level->width - 12, 4, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);

            level_add_platform(level, 2, level->height - 46, 5, theme->pltfrml_tile, theme->pltfrmf_tile, theme->pltfrmr_tile, 1);
            level_add_platform(level, 2, level->height - 42, 3, theme->pltfrml_tile, theme->pltfrmf_tile, theme->pltfrmr_tile, 1);
            level_add_platform(level, 2, level->height - 38, 3, theme->pltfrml_tile, theme->pltfrmf_tile, theme->pltfrmr_tile, 1);

            level_add_wall(level, 2, level->height - 34, level->width - 12, 5, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);

            level_add_platform(level, level->width - 8, level->height - 30, 6, theme->pltfrml_tile, theme->pltfrmf_tile, theme->pltfrmr_tile, 1);
            level_add_platform(level, level->width - 5, level->height - 27, 3, theme->pltfrml_tile, theme->pltfrmf_tile, theme->pltfrmr_tile, 1);

            level_add_stairway(level, theme, 2, level->height - 16, 3, 1, 3, 3, 0, 0, STAIRWAY_LEFT);
            level_add_stairway(level, theme, level->width - 2, level->height - 19, 3, 1, 3, 6, 0, 0, STAIRWAY_RIGHT);

            level_add_stairway(level, theme, level->width / 2, level->height - 11, 3, 1, 3, 3, 0, 0, STAIRWAY_RIGHT);
            level_add_stairway(level, theme, level->width / 2, level->height - 11, 3, 1, 3, 10, 0, 0, STAIRWAY_LEFT);

            level_add_platform(level, 5, level->height - 8, 5, theme->pltfrml_tile, theme->pltfrmf_tile, theme->pltfrmr_tile, 1);
            
            level_add_wall(level, 2, level->height - 4, 8, 4, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);

            level_add_wall(level, 13, level->height - 4, 10, 3, theme->wall_tile, 0, theme->wall_tile, 0, theme->wall_tile);
            level_add_wall(level, 26, level->height - 4, 7, 3, theme->wall_tile, 0, theme->wall_tile, 0, theme->wall_tile);
            level_add_wall(level, 36, level->height - 4, 8, 3, theme->wall_tile, 0, theme->wall_tile, 0, theme->wall_tile);

            // 224, 64, 16  Color magma and damage
            // 160, 128, 32 Color acido
            level_add_element(level, 0, level->height - 3, level->width, 2, 32, 96, 192, 5);
            level_add_wall(level, 2, level->height - 1, level->width - 2, 1, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);            
            break;
        case LEVEL_03_ROOMS:
            break;
    }
}