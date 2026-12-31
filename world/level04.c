#include "level04.h"

void level_04_builder(uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme)
{
    /* Esto es para dibujar columnas sin colision cada 10 tiles en x */
    // TileTextureDef tile = {
    //     .u = theme->wall_tile.u,
    //     .v = theme->wall_tile.v,
    //     .collision = TILE_COLL_NONE
    // };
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
        const int y_init = 10;
        const int y_end = level->height - 2;
        int current_y = y_init;
        const int x_init = 2;
        const int x_end = level->width - 2;
        const int horizontal_distance = x_end - x_init;
        const int vertical_distance = y_end - y_init;
        const int8_t slope_offset[] = { 0, 0, 1, 1, 0, 0, -1, -1 };

        for (int i = x_init; i < x_end; i++) {
            int progress = i - x_init;
            int next_progress = progress + 1;
            current_y = y_init + (vertical_distance * progress) / horizontal_distance;
            int slope_index = progress % (int)(sizeof(slope_offset) / sizeof(slope_offset[0]));

            if (i != x_init && i != x_end) {
                current_y += slope_offset[slope_index];

                if (current_y < y_init)
                    current_y = y_init;
                else if (current_y > y_end)
                    current_y = y_end;
            }

            int next_y = y_end;

            if (i != x_end) {
                int next_slope_index = next_progress % (int)(sizeof(slope_offset) / sizeof(slope_offset[0]));

                next_y = y_init + (vertical_distance * next_progress) / horizontal_distance;

                if (i + 1 != x_end) {
                    next_y += slope_offset[next_slope_index];
                }

                if (next_y < y_init) next_y = y_init;
                else if (next_y > y_end) next_y = y_end;
            }

            int slope = next_y - current_y;

            TileTextureDef tile;
            uint8_t orientation = TILE_ORIENTATION_NORMAL;

            if (slope > 0) {
                /* Pendiente hacia abajo a la derecha. */
                tile = theme->stairway_tile;
                tile.collision = TILE_COLL_STAIR_LEFT;
                orientation = TILE_ORIENTATION_NORMAL;
            }
            else if (slope < 0) {
                /* Pendiente hacia arriba a la derecha. */
                tile = theme->stairway_tile;
                tile.collision = TILE_COLL_STAIR_LEFT;
                orientation = TILE_ORIENTATION_HORIZONTAL;
            }
            else {
                /* Cima, pie o tramo horizontal. */
                tile = theme->hillf_tile;
                tile.collision = TILE_COLL_SOLID;
            }

            int surface_y = current_y - (slope < 0 ? 1 : 0);

            level_add_tile(level, i, current_y - 10, theme->hillb_tile, TILE_ORIENTATION_NORMAL);

            for (int j = 1; j < current_y - 10; j++) {
                level_add_tile(level, i, j, theme->filled_tile, TILE_ORIENTATION_NORMAL);
            }

            level_add_tile(level, i, surface_y, tile, orientation);

            for (int j = surface_y + 1; j < y_end; j++) {
                level_add_tile(level, i, j, theme->filled_tile, TILE_ORIENTATION_NORMAL);
            }
        }
        break;
    case 3: // 80 x 26 tiles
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