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
    case 1: // 34 x 33 tiles
        // S1: bloque superior solido que se estrecha hacia abajo.
        level_add_stairway(level, theme,
                           25, 1, // tx, ty
                           5, 1, // lower platform
                           5, 3, // Steps and high steps
                           2, 8, // high platform
                           1, // With base
                           0, // with border
                           0, // with border filled
                           STAIRWAY_RIGHT);
        // level_add_wall(level, 0, 9, 2, 9, theme->stairwayf_tile, 0, theme->hillf_tile, 1, theme->hillb_tile);

        // W1.
        level_add_wall(level, 30, 0, 4, 7, theme->stairwayf_tile, 0, theme->hillf_tile, 1, theme->hillb_tile);

        // S2: escalera central superior en configuracion predeterminada.
        level_add_stairway(level, theme,
                           level->width, 12, 4, 4, 4, 0, 16, 0,
                           1, 1, 1, STAIRWAY_RIGHT);

        // P1 y P2.
        level_add_platform(level, 2, 16, 4, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_platform(level, 2, 20, 4, theme->pltfrme_tile, theme->pltfrmf_tile, 1);

        // S3: escalera inferior izquierda y piso final.
        // level_add_wall(level, 0, 9, 2, 15, theme->stairwayf_tile, 0, theme->stairwayf_tile, 0, theme->stairwayf_tile);
        level_add_stairway(level, theme,
                           0, 24, 24, 2, 8, 0, 2, 0,
                           1, 0, 0, STAIRWAY_LEFT);

        // W2.
        level_add_wall(level, 30, 20, 4, 6, theme->stairwayf_tile, 0, theme->hillf_tile, 1, theme->hillb_tile);
        break;
    case 2: // 72 x 24 tiles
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