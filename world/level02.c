#include "level02.h"

void level_02_builder(uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme)
{
    /* Esto es para dibujar columnas sin colision cada 10 tiles en x */
    // TileTextureDef tile = {
    //     .u = theme->wall_tile.u,
    //     .v = theme->wall_tile.v,
    //     .collision = TILE_COLL_NONE
    // };
    switch (currentRoom)
    {
    case 1: // 60 x 15
        level_add_platform(level, level->width - 4, 4, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, level->width - 4, 8, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        // level_add_wall(level, 30, 10, 22, 3, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);
        // level_add_wall(level, 26, 1, 4, 12, theme->filled_tile, 0, theme->hillf_tile, 1, theme->hillb_tile);
        // for ( int i = 12; i < level->height - 3; i+=5 ) {
        //     level_add_platform(level, level->width - 4, i, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        // }
        // level_add_platform(level, 2, 7, 11, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        // level_add_platform(level, 15, 12, 11, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        // level_add_platform(level, 2, 17, 11, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        break;
    case 2: // 25 x 59
    {
        const uint16_t wall_width = 16;
        const uint16_t wall_height = 2;
        const uint16_t margin_x = 2;
        const uint16_t row_spacing = 10;

        if (level->width >= wall_width + margin_x * 2)
        {
            const uint16_t right_x = level->width - wall_width - margin_x;

            for (uint16_t row = 0; ; ++row)
            {
                const int32_t y = 6 + row * row_spacing;

                if (y + wall_height > (int32_t)level->height - 6)
                    break;

                const uint16_t x = (row % 2 == 0) ? right_x : margin_x;
                const uint16_t px = (row % 2 == 0) ? 2 : level->width - 5;

                level_add_wall(level, x, (uint16_t)y, wall_width, wall_height,
                            theme->filled_tile, 1, theme->hillf_tile,
                            1, theme->hillb_tile);
                level_add_platform(level, px, (uint16_t)y + 5, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
            }
        }
        break;
    }
    case 3: // 70 x 30
        // Para crear piso irregular
        level_add_stairway(level, theme, 2, 8, 5, 4, 3, 0, 9, 0, 1, 0, 0, STAIRWAY_LEFT);
        level_add_stairway(level, theme, 38, 10, 10, 4, 1, 0, 8, 0, 1, 0, 0, STAIRWAY_RIGHT);
        level_add_stairway(level, theme, 38, 10, 6, 2, 6, 0, 5, 0, 1, 1, 0, STAIRWAY_LEFT);

        level_add_platform(level, level->width - 15, level->height / 2 + 3, 7, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, level->width - 5, level->height / 2 + 6, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        level_add_stairway(level, theme, level->width - 2, level->height - 6, 7, 6, 2, 0, 8, 0, 1, 0, 0, STAIRWAY_RIGHT);
        level_add_stairway(level, theme, 55, level->height-4, 5, 3, 1, 0, 5, 0, 1, 0, 0, STAIRWAY_RIGHT);
        level_add_stairway(level, theme, 32, level->height-5, 5, 4, 2, 0, 5, 0, 1, 0, 0, STAIRWAY_LEFT);
        level_add_stairway(level, theme, 32, level->height-5, 5, 4, 1, 0, 5, 0, 1, 0, 0, STAIRWAY_RIGHT);
        level_add_stairway(level, theme, 22, level->height-4, 6, 3, 1, 0, 13, 0, 1, 0, 0, STAIRWAY_RIGHT);
        break;
    case 4: // 30 x 40
        level_add_wall(level, level->width/2, level->height/2, 18, 4, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);
        level_add_wall(level, level->width/2-4, 6, 4, level->height/2-2, theme->filled_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);
        for (int i = 8; i<level->height - 5; i+=5) {
            if ( i<level->height/2 - 1 ) {
                level_add_platform(level, level->width/2, i, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
            }
            if ( i<level->height/2 + 5 ) {
                level_add_platform(level, level->width/2-6, i, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
            }
            if ( i>level->height/2 - 5) {
                level_add_platform(level, 2, i, i == level->height - 6 ? 2 : 7, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
            }
            if ( i>level->height/2 + 9) {
                level_add_platform(level, level->width-(i == level->height - 6 ? 4 : 9), i, i == level->height - 6 ? 2 : 7, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
            }
        }
        break;
    case 5: // 128 x 64
        level_add_stairway(level, theme, 2, 6, 5, 8, 2, 0, 5, 0, 1, 0, 0, STAIRWAY_LEFT);
        level_add_stairway(level, theme, 14, 8, 20, 2, 10, 0, 20, 0, 1, 1, 0, STAIRWAY_LEFT);

        level_add_platform(level, level->width/2, 23, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);


        level_add_wall(level, level->width - 50, 9, 4, 2, theme->wall_tile, 0, theme->hillf_tile, 0, theme->hillb_tile);

        level_add_stairway(level, theme, level->width-50, 11, 15, 2, 2, 0, 20, 0, 1, 1, 0, STAIRWAY_LEFT);

        level_add_platform(level, level->width-11, 14, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, level->width-5, 17, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, level->width-11, 20, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, level->width-5, 23, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        level_add_stairway(level, theme, level->width - 2, 28, 51, 4, 2, 0, 60, 0, 1, 1, 0, STAIRWAY_RIGHT);

        level_add_platform(level, 7, 35, 6, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, 2, 40, 4, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        level_add_stairway(level, theme, 2, 45, 47, 2, 5, 0, 60, 0, 1, 1, 0, STAIRWAY_LEFT);

        level_add_platform(level, level->width-11, 54, 3, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        level_add_stairway(level, theme, level->width - 2, level->height-5, 1, 5, 2, 0, 10, 0, 0, 0, 0, STAIRWAY_RIGHT);
        break;
    case 6: // 24 x 45
        for (int i = 8; i<level->height - 3; i+=5) {
            level_add_platform(level, level->width-9, i, 7, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        }
        break;
    case LEVEL_02_ROOMS: // 20 x 15
        level_add_wall(level, 2, level->height - 5, 4, 2, theme->wall_tile, 0, theme->hillf_tile, 0, theme->hillb_tile);
        break;
    default:
        break;
    }
}