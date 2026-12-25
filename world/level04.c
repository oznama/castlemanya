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
    case 1: // 24 x 30 tiles

        level_add_stairway(level, theme, 2, level->height - 20, 3, 2, 3, 3, 3, 3, 1, 1, STAIRWAY_LEFT);

        level_add_stairway(level, theme, 0, 10, 8, 3, 2, 3, 5, 3, 1, 0, STAIRWAY_LEFT);
        level_add_stairway(level, theme, level->width, 10, 8, 3, 2, 3, 5, 3, 1, 0, STAIRWAY_RIGHT);
        break;
    case LEVEL_04_ROOMS:
        /* code */
        break;
    default:
        break;
    }
}