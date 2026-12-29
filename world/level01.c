#include "level01.h"

void level_01_builder(uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme)
{
    /* Esto es para dibujar columnas sin colision cada 10 tiles en x */
    // TileTextureDef tile = {
    //     .u = theme->wall_tile.u,
    //     .v = theme->wall_tile.v,
    //     .collision = TILE_COLL_NONE
    // };
    switch (currentRoom)
    {
    case 1: // 40 x 15 tiles
        /* code */
        break;
    case 2: // 40 x 25
        level_add_stairway(level, theme, 2, 5, 5, 2, 7, 0, 2, 0, 1, 1, 0, STAIRWAY_LEFT);
        level_add_stairway(level, theme, level->width - 2, 5, 5, 2, 7, 0, 2, 0, 1, 1, 0, STAIRWAY_RIGHT);
        // level_add_platform(level, level->width / 2 - 5, 12, 10, theme->pltfrme_tile, theme->pltfrmf_tile, 1);
        level_add_stairway(level, theme, level->width / 2, 17, 3, 1, 5, 0, 3, 0, 0, 0, 0, STAIRWAY_RIGHT);
        level_add_stairway(level, theme, level->width / 2, 17, 3, 1, 5, 0, 3, 0, 0, 0, 0, STAIRWAY_LEFT);
        // TODO Agregar a personaje en habitacion 3 que habilitara el acceso pagando 500 pesos
        // level_add_wall(level, 2, level->height - 1, 5, 1, theme->wall_tile, 0, theme->wall_tile, 0, theme->wall_tile);
        break;
    case 3: // 20 x 15
        level_add_wall(level, level->width - 6, level->height - 5, 4, 2, theme->wall_tile, 0, theme->hillf_tile, 0, theme->hillb_tile);
        break;
    case LEVEL_01_ROOMS: // 40 x 15
        /* code */
        break;
    default:
        break;
    }
}