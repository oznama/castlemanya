#include "level04.h"

void level_04_builder(uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme)
{
    /* Esto es para dibujar columnas sin colision cada 10 tiles en x */
    // TileTextureDef tile = {
    //     .u = theme->wall_tile.u,
    //     .v = theme->wall_tile.v,
    //     .collision = TILE_COLL_NONE
    // };
    static const int8_t slope_offsets_room2[] = { 0, 0, 1, 1, 0, 0 };
    static const int8_t slope_offsets_room3[] = { 0, 0, 1, 1, 0, 0, -1, -1 };

    switch (currentRoom)
    {
    case 1: // 28 x 26 tiles

        // level_add_tile(level, 14, 3, theme->slopel_tile, TILE_ORIENTATION_NORMAL);
        // level_add_tile(level, 16, 3, theme->slopel_tile, TILE_ORIENTATION_HORIZONTAL);
        // level_add_tile(level, 18, 3, theme->slopel_tile, TILE_ORIENTATION_VERTICAL);
        // level_add_tile(level, 20, 3, theme->slopel_tile, TILE_ORIENTATION_HORIZONTAL_VERTICAL);

        // level_add_tile(level, 14, 5, theme->slopeh_tile, TILE_ORIENTATION_NORMAL);
        // level_add_tile(level, 16, 5, theme->slopeh_tile, TILE_ORIENTATION_HORIZONTAL);
        // level_add_tile(level, 18, 5, theme->slopeh_tile, TILE_ORIENTATION_VERTICAL);
        // level_add_tile(level, 20, 5, theme->slopeh_tile, TILE_ORIENTATION_HORIZONTAL_VERTICAL);

        // level_add_tile(level, 14, 7, theme->slopef_tile, TILE_ORIENTATION_NORMAL);
        // level_add_tile(level, 16, 7, theme->slopef_tile, TILE_ORIENTATION_HORIZONTAL);
        // level_add_tile(level, 18, 7, theme->slopef_tile, TILE_ORIENTATION_VERTICAL);
        // level_add_tile(level, 20, 7, theme->slopef_tile, TILE_ORIENTATION_HORIZONTAL_VERTICAL);

        level_add_wall(level, 14, 11, 12, 4, theme->stairwayf_tile, 1, theme->hillf_tile, 1, theme->hillb_tile);
        level_add_tile(level, 13, 11, theme->slopef_tile, TILE_ORIENTATION_HORIZONTAL);
        level_add_tile(level, 12, 11, theme->slopeh_tile, TILE_ORIENTATION_HORIZONTAL);
        level_add_tile(level, 12, 12, theme->hillef1_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 13, 12, theme->stairwayf_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 12, 13, theme->hillef1_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 13, 13, theme->stairwayf_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 12, 14, theme->hillb_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 13, 14, theme->hillb_tile, TILE_ORIENTATION_NORMAL);

        for(int i = 4; i < level->width - 3; i++) {
            level_add_tile(level, i, 1, theme->hillf_tile, TILE_ORIENTATION_VERTICAL);
            level_add_tile(level, i, level->height - 3, theme->hillf_tile, TILE_ORIENTATION_NORMAL);
        }
        for(int i = 2; i < level->height-3; i++) {
            if ( i>2) {
                level_add_tile(level, 2, i, theme->hillef1_tile, TILE_ORIENTATION_HORIZONTAL);
            }
            if ((i<6 || i>14) && i<level->height-8) {
                level_add_tile(level, level->width - 3, i, theme->hillef1_tile, TILE_ORIENTATION_NORMAL);
            }
        }

        level_add_tile(level, level->width - 3, level->height - 3, theme->innercorner_tile, TILE_ORIENTATION_HORIZONTAL);
        level_add_tile(level, level->width - 3, 1, theme->innercorner_tile, TILE_ORIENTATION_HORIZONTAL_VERTICAL);

        level_add_tile(level, 3, 22, theme->stairway_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 3, 23, theme->stairwayb_tile, TILE_ORIENTATION_NORMAL);

        level_add_tile(level, 1, 3, theme->stairwayf_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 2, 2, theme->stairwayf_tile, TILE_ORIENTATION_NORMAL);
        level_add_tile(level, 2, 1, theme->innercorner_tile, TILE_ORIENTATION_VERTICAL);
        level_add_tile(level, 3, 2, theme->slopef_tile, TILE_ORIENTATION_VERTICAL);

        level_add_platform(level, 3, 11, 5, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, 3, 15, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, 3, 19, 2, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        break;
    case 2: // 72 x 24 tiles
        level_add_irregular_slope(level,
            3, level->width - 3,
            10, level->height - 2,
            slope_offsets_room2,
            sizeof(slope_offsets_room2) / sizeof(slope_offsets_room2[0]),
            theme->stairway_tile,
            theme->hillf_tile,
            theme->hillb_tile,
            theme->filled_tile
        );
        break;
    case 3: // 80 x 26 tiles
        level_add_irregular_slope(level,
            3, level->width - 3,
            10, level->height - 2,
            slope_offsets_room3,
            sizeof(slope_offsets_room3) / sizeof(slope_offsets_room3[0]),
            theme->stairway_tile,
            theme->hillf_tile,
            theme->hillb_tile,
            theme->filled_tile
        );
        break;
    case 4: // 38 x 56 tiles
        break;
    case 5: // 64 x 24 tiles
        break;
    case 6: // 32 x 22 tiles
        break;
    case 7: // 76 x 25 tiles
        break;
    case 8: // 88 x 27 tiles
        break;
    case 9: // 96 x 24 tiles
        break;
    case 10: // 44 x 24 tiles
        break;
    default:
        break;
    }
}