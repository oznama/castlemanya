#include <string.h>
#include "level_generator.h"
#include "../../graphics/graphic.h"
#include "../../graphics/door.h"

/* Helper clamp */
static inline int32_t clamp_i32(int32_t val, int32_t min, int32_t max)
{
    if (val < min)
        return min;
    if (val > max)
        return max;
    return val;
}

static inline TileTextureDef flip_tile_u(TileTextureDef tile)
{
    tile.flip_u = !tile.flip_u;
    return tile;
}

static void level_fill_stairway_border(
    DynamicLevel *level, const LevelThemeTextures *theme,
    uint16_t tx, uint16_t ty, uint16_t height,
    uint8_t with_base, uint8_t flip)
{
    if (height == 0)
        return;

    for (uint16_t i = 0; i < height; i++)
    {
        TileTextureDef tile;

        if (i == 0)
            tile = theme->hille_tile;
        else if (with_base && i == height - 1)
            tile = theme->hillb_tile;
        else if (height == 2 || (with_base && height == 3))
            tile = theme->hillef2_tile;
        else if (i & 1)
            tile = theme->hillef1_tile;
        else
            tile = theme->hillef2_tile;

        level_set_tile(level, tx, ty + i, flip ? flip_tile_u(tile) : tile);
    }
}

static LevelTile *level_tile_at(DynamicLevel *level, uint16_t tx, uint16_t ty)
{
    return level->level_orientation == LEVEL_VERTICAL
        ? &level->tiles[tx][ty]
        : &level->tiles[ty][tx];
}

static const LevelTile *level_tile_at_const(
    const DynamicLevel *level, uint16_t tx, uint16_t ty)
{
    return level->level_orientation == LEVEL_VERTICAL
        ? &level->tiles[tx][ty]
        : &level->tiles[ty][tx];
}

static void level_border_add_opening(
    BorderOpening *openings,
    uint8_t *count,
    uint16_t start,
    uint16_t size)
{
    if (!openings || !count || *count >= LEVEL_MAX_OPENINGS)
        return;

    uint8_t idx = *count;
    openings[idx].start = start;
    openings[idx].size = size;
    openings[idx].active = 1;
    openings[idx].progress_id = 0;
    (*count)++;
}

void level_init(DynamicLevel *level, uint16_t width_tiles, uint16_t height_tiles, LEVEL_ORIENTATION level_orientation, CD_TEXTURE *tileset_tim)
{
    if (!level)
        return;

    if (width_tiles == 0)
        width_tiles = 1;
    if (height_tiles == 0)
        height_tiles = 1;

    if (level_orientation == LEVEL_VERTICAL ? width_tiles > LEVEL_MAX_HEIGHT : width_tiles > LEVEL_MAX_WIDTH)
        width_tiles = level_orientation == LEVEL_VERTICAL ? LEVEL_MAX_HEIGHT : LEVEL_MAX_WIDTH;
    if (level_orientation == LEVEL_VERTICAL ? height_tiles > LEVEL_MAX_WIDTH : height_tiles > LEVEL_MAX_HEIGHT)
        height_tiles = level_orientation == LEVEL_VERTICAL ? LEVEL_MAX_WIDTH : LEVEL_MAX_HEIGHT;

    level->width = width_tiles;
    level->height = height_tiles;
    level->pixel_width = (uint32_t)width_tiles * TILE_SIZE;
    level->pixel_height = (uint32_t)height_tiles * TILE_SIZE;
    level->level_orientation = level_orientation;
    level->tileset = tileset_tim;
    level->use_bg_tile = 0;
    memset(&level->bg_tile, 0, sizeof(level->bg_tile));
    level->use_background_color = 0;
    memset(&level->background_color, 0, sizeof(level->background_color));
    memset(level->background, 0, sizeof(level->background));
    level->background_count = 0;
    level->background_layout =
        BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC_VERTICAL_IMAGES;

    level->camera.x = 0;
    level->camera.y = 0;
    level->camera.viewport_w = SCREEN_XRES;
    level->camera.viewport_h = SCREEN_YRES;

    memset(level->doors, 0, sizeof(level->doors));
    level->door_count = 0;

    level_clear(level);
}

void level_clear(DynamicLevel *level)
{
    if (!level)
        return;
    memset(level->tiles, 0, sizeof(level->tiles));
    memset(level->elements, 0, sizeof(level->elements));
    level->element_count = 0;
}

void level_set_tile(DynamicLevel *level, uint16_t tx, uint16_t ty, TileTextureDef tile_def)
{
    if (!level)
        return;
    if (tx >= level->width || ty >= level->height)
        return;

    LevelTile *tile = level_tile_at(level, tx, ty);
    tile->u = tile_def.u;
    tile->v = tile_def.v;
    tile->collision_type = (uint8_t)tile_def.collision;
    tile->custom_z = tile_def.custom_z;
    tile->flip_u = tile_def.flip_u != 0;
    tile->orientation = TILE_ORIENTATION_NORMAL;
    tile->active = 1;
}

void level_add_tile(DynamicLevel *level, uint16_t tx, uint16_t ty,
                    TileTextureDef tile, TileOrientation orientation)
{
    if (!level || tx >= level->width || ty >= level->height)
        return;

    level_set_tile(level, tx, ty, tile);
    level_tile_at(level, tx, ty)->orientation =
        (uint8_t)(orientation <= TILE_ORIENTATION_HORIZONTAL_VERTICAL
            ? orientation
            : TILE_ORIENTATION_NORMAL);
}

void level_set_background(DynamicLevel *level,
                          CD_TEXTURE background_tim[BACKGROUND_MAX],
                          uint8_t count,
                          BackgroundLayout layout)
{
    if (!level || !background_tim)
        return;

    if (count > BACKGROUND_MAX)
        count = BACKGROUND_MAX;

    memcpy(level->background, background_tim, sizeof(level->background));
    level->background_count = count;
    level->background_layout = layout;
}

void level_set_background_color(DynamicLevel *level, RGBColor color)
{
    if (!level)
        return;

    level->background_color = color;
    level->use_background_color = 1;
}

void level_clear_doors(DynamicLevel *level)
{
    if (!level)
        return;
    memset(level->doors, 0, sizeof(level->doors));
    level->door_count = 0;
}

int8_t level_add_door(DynamicLevel *level, int32_t x, int32_t y, uint8_t rotateu, uint8_t open, uint8_t type)
{
    if (!level)
        return -1;

    if (level->door_count >= LEVEL_MAX_DOORS)
        return -1;

    uint8_t idx = level->door_count;
    level->doors[idx].x = x;
    level->doors[idx].y = y;
    level->doors[idx].rotateu = rotateu;
    level->doors[idx].open = open;
    level->doors[idx].active = 1;
    level->doors[idx].current_frame = 0;
    level->doors[idx].timer = 0;
    level->doors[idx].type = type;
    level->doors[idx].target_room = -1;
    level->doors[idx].target_level = -1;
    level->doors[idx].target_x = -1;
    level->doors[idx].target_y = -1;

    level->door_count++;
    return (int8_t)idx;
}

LevelDoor *level_get_door(DynamicLevel *level, uint8_t index)
{
    if (!level || index >= level->door_count)
        return NULL;
    return &level->doors[index];
}

LevelDoor *level_get_door_by_type(DynamicLevel *level, uint8_t type)
{
    if (!level)
        return NULL;

    for (uint8_t i = 0; i < level->door_count; i++)
    {
        if (level->doors[i].active && level->doors[i].type == type)
        {
            return &level->doors[i];
        }
    }
    return NULL;
}

LevelDoor *level_get_enter_door(DynamicLevel *level)
{
    return level_get_door_by_type(level, DOOR_TYPE_ENTER);
}

LevelDoor *level_get_exit_door(DynamicLevel *level)
{
    return level_get_door_by_type(level, DOOR_TYPE_EXIT);
}

static void level_set_door_properties(LevelDoor *door, const LevelDoor *door_config, uint8_t type)
{
    door->x = door_config->x;
    door->y = door_config->y;
    door->rotateu = door_config->rotateu;
    door->open = door_config->open;
    door->active = 1;
    door->type = type;
    door->target_room = (door_config->target_room > 0) ? door_config->target_room : -1;
    door->target_level = (door_config->target_level > 0) ? door_config->target_level : -1;
    door->target_x = door_config->target_x;
    door->target_y = door_config->target_y;
}

void level_set_enter_door(DynamicLevel *level, const LevelDoor *door_config)
{
    if (!level || !door_config)
        return;

    LevelDoor *door = level_get_enter_door(level);
    if (!door)
    {
        int8_t index = level_add_door(
            level,
            door_config->x,
            door_config->y,
            door_config->rotateu,
            door_config->open,
            DOOR_TYPE_ENTER);
        if (index >= 0)
            door = level_get_door(level, (uint8_t)index);
    }

    if (door)
    {
        level_set_door_properties(door, door_config, DOOR_TYPE_ENTER);
    }
}

void level_set_exit_door(DynamicLevel *level, const LevelDoor *door_config)
{
    if (!level || !door_config)
        return;

    LevelDoor *door = level_get_exit_door(level);
    if (!door)
    {
        int8_t index = level_add_door(
            level,
            door_config->x,
            door_config->y,
            door_config->rotateu,
            door_config->open,
            DOOR_TYPE_EXIT);
        if (index >= 0)
            door = level_get_door(level, (uint8_t)index);
    }

    if (door)
    {
        level_set_door_properties(door, door_config, DOOR_TYPE_EXIT);
    }
}

void level_border_add_floor_opening(LevelSkipBorder *border, uint16_t start_tx, uint16_t size_tx)
{
    if (!border)
        return;

    level_border_add_opening(border->floor_openings, &border->floor_openings_count, start_tx, size_tx);
}

void level_border_add_ceiling_opening(LevelSkipBorder *border, uint16_t start_tx, uint16_t size_tx)
{
    if (!border)
        return;

    level_border_add_opening(border->ceiling_openings, &border->ceiling_openings_count, start_tx, size_tx);
}

void level_border_add_wall_left_opening(LevelSkipBorder *border, uint16_t start_ty, uint16_t size_ty)
{
    if (!border)
        return;

    level_border_add_opening(border->wall_left_openings, &border->wall_left_openings_count, start_ty, size_ty);
}

void level_border_add_wall_right_opening(LevelSkipBorder *border, uint16_t start_ty, uint16_t size_ty)
{
    if (!border)
        return;

    level_border_add_opening(border->wall_right_openings, &border->wall_right_openings_count, start_ty, size_ty);
}

const BorderOpening *level_border_find_opening_at(const BorderOpening *openings, uint8_t count, uint16_t pos)
{
    if (!openings || count == 0)
        return NULL;

    for (uint8_t i = 0; i < count; i++)
    {
        if (openings[i].active && pos >= openings[i].start && pos < (openings[i].start + openings[i].size))
        {
            return &openings[i];
        }
    }
    return NULL;
}

bool level_border_has_opening_at(const BorderOpening *openings, uint8_t count, uint16_t pos)
{
    if (!openings || count == 0)
        return false;

    for (uint8_t i = 0; i < count; i++)
    {
        if (pos >= openings[i].start && pos < (openings[i].start + openings[i].size))
            return true;
    }

    return false;
}

static inline bool is_in_opening(uint16_t pos, const BorderOpening *openings, uint8_t count)
{
    return level_border_find_opening_at(openings, count, pos) != NULL;
}

void level_build_border(DynamicLevel *level,
                        TileTextureDef floor_tile, uint8_t floor_thickness,
                        TileTextureDef ceiling_tile, uint8_t ceiling_thickness,
                        TileTextureDef wall_tile, uint8_t wall_thickness,
                        TileTextureDef filled_tile,
                        LevelSkipBorder skip_border)
{
    if (!level)
        return;

    uint16_t w = level->width;
    uint16_t h = level->height;

    /* Paredes laterales (izquierda y derecha) con soporte para huecos/aberturas */
    if (!skip_border.skip_wall_left || !skip_border.skip_wall_right) {
        for (uint8_t t = 0; t < wall_thickness && t < w; t++)
        {
            for (uint16_t y = 0; y < h; y++)
            {
                if (!skip_border.skip_wall_left)
                {
                    if (!is_in_opening(y, skip_border.wall_left_openings, skip_border.wall_left_openings_count))
                    {
                        level_set_tile(level, t, y, wall_tile);
                    }
                }
                if (!skip_border.skip_wall_right)
                {
                    if (!is_in_opening(y, skip_border.wall_right_openings, skip_border.wall_right_openings_count))
                    {
                        level_set_tile(level, w - 1 - t, y, wall_tile);
                    }
                }
            }
        }
    }

    /* Techo con soporte para huecos/aberturas */
    if (!skip_border.skip_ceiling) {
        for (uint8_t t = 0; t < ceiling_thickness && t < h; t++)
        {
            for (uint16_t x = 0; x < w; x++)
            {
                if (!is_in_opening(x, skip_border.ceiling_openings, skip_border.ceiling_openings_count))
                {
                    level_set_tile(level, x, t, ceiling_tile);
                }
            }
        }
    }

    /* Piso con soporte para huecos/aberturas */
    if (!skip_border.skip_floor) {
        for (uint8_t t = 0; t < floor_thickness && t < h; t++)
        {
            uint16_t y = h - 1 - t;
            for (uint16_t x = 0; x < w; x++)
            {
                if (!is_in_opening(x, skip_border.floor_openings, skip_border.floor_openings_count))
                {
                    level_set_tile(level, x, y, t == floor_thickness - 1 ? floor_tile : filled_tile);
                }
            }
        }
    }
}

void level_add_platform(DynamicLevel *level, uint16_t tx, uint16_t ty, uint16_t length_tiles,
                        TileTextureDef pltfrme_tile,
                        TileTextureDef pltfrmf_tile,
                        bool is_oneway)
{
    if (!level)
        return;
    if (ty >= level->height)
        return;

    pltfrme_tile.collision = is_oneway ? TILE_COLL_ONEWAY : TILE_COLL_SOLID;
    pltfrmf_tile.collision = is_oneway ? TILE_COLL_ONEWAY : TILE_COLL_SOLID;

    for (uint16_t i = 0; i < length_tiles; i++)
    {
        uint16_t x = tx + i;
        if (x >= level->width)
            break;
        TileTextureDef tile = pltfrmf_tile;
        if (i == 0)
            tile = pltfrme_tile;
        else if (i == length_tiles - 1)
        {
            tile = pltfrme_tile;
            tile.flip_u = !tile.flip_u;
        }
        level_set_tile(level, x, ty, tile);
    }
}

void level_add_wall(DynamicLevel *level, uint16_t tx, uint16_t ty, uint16_t width_tiles, uint16_t height_tiles,
                    TileTextureDef hill_tile,
                    uint8_t use_top_tile, TileTextureDef hill_top_tile,
                    uint8_t use_down_tile, TileTextureDef hill_down_tile)
{
    if (!level)
        return;
    if (tx >= level->width)
        return;

    // Estas propiedades ya se las asigno al iniciarlizar la textura
    // hill_tile.collision = TILE_COLL_SOLID;
    // hill_top_tile.collision = TILE_COLL_SOLID;

    for (uint16_t x=tx; x<tx+width_tiles; x++) {
        for (uint16_t i = 0; i < height_tiles; i++)
        {
            uint16_t y = ty + i;
            if (y >= level->height)
                break;
            if (use_top_tile && i == 0) level_set_tile(level, x, y, hill_top_tile);
            else if (use_down_tile && i == height_tiles - 1) level_set_tile(level, x, y, hill_down_tile);
            else level_set_tile(level, x, y, hill_tile);
        }
    }
}

void level_add_element(DynamicLevel *level,
                       uint16_t tx, uint16_t ty,
                       uint16_t width_tiles, uint16_t height_tiles,
                       uint8_t r, uint8_t g, uint8_t b,
                       uint16_t damage)
{
    if (!level || tx >= level->width || ty >= level->height)
        return;
    if (width_tiles == 0 || height_tiles == 0)
        return;
    if (level->element_count >= LEVEL_MAX_ELEMENTS)
        return;

    uint16_t max_width = level->width - tx;
    uint16_t max_height = level->height - ty;
    if (width_tiles > max_width)
        width_tiles = max_width;
    if (height_tiles > max_height)
        height_tiles = max_height;

    LevelElement *element = &level->elements[level->element_count];
    element->tx = tx;
    element->ty = ty;
    element->width_tiles = width_tiles;
    element->height_tiles = height_tiles;
    element->r = r;
    element->g = g;
    element->b = b;
    element->damage = damage;
    element->active = 1;
    level->element_count++;
}

void level_add_stairway(DynamicLevel *level, const LevelThemeTextures *theme,
                        uint16_t tx, uint16_t ty,
                        uint16_t lower_w, uint16_t lower_h,
                        uint8_t steps, uint16_t step_h,
                        uint16_t base_w, uint16_t upper_h,
                        uint8_t with_base, uint8_t with_border, uint8_t with_border_filled,
                        STAIRWAY_DIRECTION direction)
{
    if (!level || !theme)
        return;
    if (ty >= level->height)
        return;

    uint16_t base_width = lower_w + steps + base_w;
    uint16_t lower_ty = ty + steps;
    uint16_t lower_height = lower_h ? lower_h : 1;
    uint16_t upper_height = upper_h ? upper_h : (uint16_t)steps + 1;
    uint16_t lower_base_width =
        (upper_h == 0 && step_h == 0) ? base_width : lower_w;

    if (direction == STAIRWAY_LEFT)
    {
        TileTextureDef stair_def = theme->stairway_tile;
        stair_def.collision = TILE_COLL_STAIR_LEFT;

        // Inicio de plataforma (parte baja)
        uint16_t lower_tx = tx + base_w + steps;
        if (lower_w > with_border)
        {
            level_add_wall(level, lower_tx, lower_ty, lower_w - with_border, 1,
                           theme->stairwayf_tile, 1, theme->hillf_tile,
                           0, theme->stairwayf_tile);
        }
        if (with_border && lower_w > 0)
        {
            level_add_wall(level, lower_tx + lower_w - 1, lower_ty, 1, 1,
                           theme->stairwayf_tile, 1, flip_tile_u(theme->hille_tile),
                           0, theme->stairwayf_tile);
        }
        if (lower_height > 1)
        {
            uint16_t lower_base_x =
                (lower_base_width == base_width) ? tx : lower_tx;
            level_add_wall(level, lower_base_x, lower_ty + 1, lower_base_width,
                           lower_height - 1,
                           theme->stairwayf_tile, 0, theme->stairwayf_tile,
                           with_base, theme->hillb_tile);
        }
        if (with_border_filled && lower_w > 0)
        {
            level_fill_stairway_border(
                level, theme, lower_tx + lower_w - 1, lower_ty,
                lower_height, with_base, 1);
        }

        // Escalones
        uint16_t step_y = lower_ty;
        for (int16_t i = steps - 1, j = 0; i >= 0; i--, j++)
        {
            uint16_t step_height = step_h
                ? (step_h > 1 ? step_h : 2)
                : (uint16_t)2 + j;
            uint16_t step_x = tx + base_w + i;
            uint16_t ramp_y = step_y - 1;

            level_set_tile(level, step_x, ramp_y, stair_def);
            level_set_tile(level, step_x, ramp_y + 1,
                           theme->stairwayb_tile);
            for (uint16_t fill_y = 2; fill_y < step_height - 1; fill_y++)
            {
                level_set_tile(level, step_x, ramp_y + fill_y,
                               theme->stairwayf_tile);
            }
            if (step_height > 2)
            {
                level_set_tile(level, step_x, ramp_y + step_height - 1,
                               step_h ? theme->hillb_tile
                                      : theme->stairwayf_tile);
            }
            step_y = ramp_y;
        }

        // Final de plataforma (parte alta)
        level_add_wall(level, tx, ty, base_w, upper_height,
                       theme->stairwayf_tile, 1, theme->hillf_tile,
                       upper_h != 0, theme->hillb_tile);
    }
    else if (direction == STAIRWAY_RIGHT)
    {
        TileTextureDef stair_def = theme->stairway_tile;
        stair_def.collision = TILE_COLL_STAIR_LEFT;
        stair_def.flip_u = !stair_def.flip_u;
        TileTextureDef stair_fill_def = flip_tile_u(theme->stairwayf_tile);
        TileTextureDef stair_base_def = flip_tile_u(theme->stairwayb_tile);
        TileTextureDef hill_base_def = flip_tile_u(theme->hillb_tile);

        uint16_t base_tx = tx - base_width;
        // Inicio de plataforma (parte baja)
        if (with_border && lower_w > 0)
        {
            level_add_wall(level, base_tx, lower_ty, 1, 1,
                           stair_fill_def, 1, theme->hille_tile,
                           0, stair_fill_def);
        }
        if (lower_w > with_border)
        {
            level_add_wall(level, base_tx + with_border, lower_ty, lower_w - with_border, 1,
                           stair_fill_def, 1, theme->hillf_tile,
                           0, stair_fill_def);
        }
        if (lower_height > 1)
        {
            level_add_wall(level, base_tx, lower_ty + 1, lower_base_width,
                           lower_height - 1,
                           stair_fill_def, 0, stair_fill_def,
                           with_base, hill_base_def);
        }
        if (with_border_filled && lower_w > 0)
        {
            level_fill_stairway_border(
                level, theme, base_tx, lower_ty,
                lower_height, with_base, 0);
        }

        // Escalones
        uint16_t aux_x = base_tx + lower_w;
        uint16_t step_y = lower_ty;
        for (int16_t i = 0; i < steps; i++)
        {
            uint16_t step_height = step_h
                ? (step_h > 1 ? step_h : 2)
                : (uint16_t)2 + i;
            uint16_t step_x = aux_x + i;
            uint16_t ramp_y = step_y - 1;

            level_set_tile(level, step_x, ramp_y, stair_def);
            level_set_tile(level, step_x, ramp_y + 1, stair_base_def);
            for (uint16_t fill_y = 2; fill_y < step_height - 1; fill_y++)
            {
                level_set_tile(level, step_x, ramp_y + fill_y, stair_fill_def);
            }
            if (step_height > 2)
            {
                level_set_tile(level, step_x, ramp_y + step_height - 1,
                               step_h ? hill_base_def : stair_fill_def);
            }
            step_y = ramp_y;
        }

        // Final de plataforma (parte alta)
        level_add_wall(level, aux_x + steps, ty, base_w, upper_height,
                       stair_fill_def, 1, theme->hillf_tile,
                       upper_h != 0, hill_base_def);
    }
}

void level_add_irregular_slope(DynamicLevel *level,
                               uint16_t x_init, uint16_t x_end,
                               uint16_t y_init, uint16_t y_end,
                               const int8_t slope_offset[],
                               uint16_t slope_offset_count,
                               TileTextureDef stairway_tile,
                               TileTextureDef hill_tile,
                               TileTextureDef hillb_tile,
                               TileTextureDef filled_tile)
{
    if (!level || !slope_offset || slope_offset_count == 0 || x_end <= x_init)
        return;

    int current_y = y_init;
    const int horizontal_distance = x_end - x_init;
    const int vertical_distance = y_end - y_init;
    for (int i = x_init; i < x_end; i++) {
        int progress = i - x_init;
        int next_progress = progress + 1;
        current_y = y_init + (vertical_distance * progress) / horizontal_distance;
        int slope_index = progress % (int)slope_offset_count;

        if (i != x_init && i != x_end) {
            current_y += slope_offset[slope_index];

            if (current_y < y_init)
                current_y = y_init;
            else if (current_y > y_end)
                current_y = y_end;
        }

        int next_y = y_end;

        if (i != x_end) {
            int next_slope_index = next_progress % (int)slope_offset_count;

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
            tile = stairway_tile;
            tile.collision = TILE_COLL_STAIR_LEFT;
            orientation = TILE_ORIENTATION_NORMAL;
        }
        else if (slope < 0) {
            /* Pendiente hacia arriba a la derecha. */
            tile = stairway_tile;
            tile.collision = TILE_COLL_STAIR_LEFT;
            orientation = TILE_ORIENTATION_HORIZONTAL;
        }
        else {
            /* Cima, pie o tramo horizontal. */
            tile = hill_tile;
            tile.collision = TILE_COLL_SOLID;
        }

        int surface_y = current_y - (slope < 0 ? 1 : 0);

        level_add_tile(level, i, current_y - 10, hillb_tile, TILE_ORIENTATION_NORMAL);

        for (int j = 1; j < current_y - 10; j++) {
            level_add_tile(level, i, j, filled_tile, TILE_ORIENTATION_NORMAL);
        }

        level_add_tile(level, i, surface_y, tile, orientation);

        for (int j = surface_y + 1; j < y_end; j++) {
            level_add_tile(level, i, j, filled_tile, TILE_ORIENTATION_NORMAL);
        }
    }
}

void level_fill_rect(DynamicLevel *level, uint16_t tx, uint16_t ty, uint16_t w_tiles, uint16_t h_tiles,
                     TileTextureDef tile_def)
{
    if (!level)
        return;

    for (uint16_t y = 0; y < h_tiles; y++)
    {
        uint16_t curr_y = ty + y;
        if (curr_y >= level->height)
            break;

        for (uint16_t x = 0; x < w_tiles; x++)
        {
            uint16_t curr_x = tx + x;
            if (curr_x >= level->width)
                break;

            level_set_tile(level, curr_x, curr_y, tile_def);
        }
    }
}

void level_generate_base(DynamicLevel *level, uint16_t width_tiles, uint16_t height_tiles, LEVEL_ORIENTATION level_orientation,
                         CD_TEXTURE *tileset_tim, const LevelThemeTextures *theme,
                         LevelSkipBorder skip_border)
{
    if (!level || !theme)
        return;

    level_init(level, width_tiles, height_tiles, level_orientation, tileset_tim);

    level->bg_tile = theme->bg_tile;
    level->use_bg_tile = theme->use_bg_tile;

    /* 1. Construir perimetro seguro: piso de 3 tiles, techo de 2 tiles, paredes de 2 tiles */
    level_build_border(level,
                       theme->floor_tile, 3,
                       theme->ceiling_tile, 1,
                       theme->wall_tile, 2,
                       theme->filled_tile,
                       skip_border);
}

/* ========================================================================= */
/* CAMARA Y SCROLL                                                           */
/* ========================================================================= */

void level_update_camera(DynamicLevel *level, int32_t target_x, int32_t target_y, int32_t target_w, int32_t target_h)
{
    if (!level)
        return;

    /* Centrar la camara en el objetivo */
    int32_t center_x = target_x + (target_w / 2);
    int32_t center_y = target_y + (target_h / 2);

    int32_t cam_x = center_x - (level->camera.viewport_w / 2);
    int32_t cam_y = center_y - (level->camera.viewport_h / 2);

    level_set_camera_pos(level, cam_x, cam_y);
}

void level_get_camera_pos(const DynamicLevel *level, int32_t *out_cam_x, int32_t *out_cam_y)
{
    if (!level)
        return;
    if (out_cam_x)
        *out_cam_x = level->camera.x;
    if (out_cam_y)
        *out_cam_y = level->camera.y;
}

void level_set_camera_pos(DynamicLevel *level, int32_t cam_x, int32_t cam_y)
{
    if (!level)
        return;

    int32_t max_cam_x = (int32_t)level->pixel_width - level->camera.viewport_w;
    int32_t max_cam_y = (int32_t)level->pixel_height - level->camera.viewport_h;

    if (max_cam_x < 0)
        max_cam_x = 0;
    if (max_cam_y < 0)
        max_cam_y = 0;

    level->camera.x = clamp_i32(cam_x, 0, max_cam_x);
    level->camera.y = clamp_i32(cam_y, 0, max_cam_y);
}

/* ========================================================================= */
/* RENDERIZADO CON FRUSTUM CULLING                                           */
/* ========================================================================= */

static int background_uv_origin(
    const CD_TEXTURE *texture,
    uint8_t *u,
    uint8_t *v)
{
    uint8_t pixels_per_word = cd_texture_pixels_per_vram_word(texture);

    if (pixels_per_word == 0)
        return 0;

    *u = (uint8_t)((texture->image_x & 63u) * pixels_per_word);
    *v = (uint8_t)(texture->image_y & 255u);
    return 1;
}

static void render_background_row(
    const DynamicLevel *level,
    uint8_t first_index,
    int8_t alternate_index,
    int32_t y,
    uint16_t parallax_x_q8)
{
    int32_t scroll_x =
        (int32_t)(((int64_t)level->camera.x * parallax_x_q8) >> 8);
    uint32_t first_width = level->background[first_index].image_width;
    uint32_t alternate_width = alternate_index >= 0
        ? level->background[(uint8_t)alternate_index].image_width
        : 0;

    if (first_width == 0 || (alternate_index >= 0 && alternate_width == 0))
        return;

    uint32_t cycle_width = first_width + alternate_width;
    int32_t cycle_offset = (int32_t)(scroll_x % cycle_width);
    uint8_t sequence_index = alternate_index >= 0 &&
        cycle_offset >= (int32_t)first_width;
    int32_t x = sequence_index == 0
        ? -cycle_offset
        : -((int32_t)(cycle_offset - first_width));

    while (x < level->camera.viewport_w)
    {
        uint8_t texture_index = sequence_index == 0
            ? first_index
            : (uint8_t)alternate_index;
        CD_TEXTURE texture = level->background[texture_index];
        int32_t image_width = texture.image_width;
        int32_t draw_width = image_width;
        uint8_t u, v;

        if (x + draw_width > level->camera.viewport_w)
            draw_width = level->camera.viewport_w - x;

        if (!background_uv_origin(&texture, &u, &v))
            return;

        render_poly_ft4_z(
            texture,
            x, y, (uint32_t)draw_width, texture.image_height,
            u, v, 128, 128, 128,
            0, 0, Z_BG_IMG);

        x += image_width;
        if (alternate_index >= 0)
            sequence_index ^= 1u;
    }
}

static void render_background_tile_fill(const DynamicLevel *level, int32_t start_y)
{
    CD_TEXTURE tileset = *level->tileset;

    for (int32_t y = start_y; y < level->camera.viewport_h; y += TILE_SIZE)
    {
        int32_t draw_h = level->camera.viewport_h - y;
        if (draw_h > TILE_SIZE)
            draw_h = TILE_SIZE;

        for (int32_t x = 0; x < level->camera.viewport_w; x += TILE_SIZE)
        {
            int32_t draw_w = level->camera.viewport_w - x;
            if (draw_w > TILE_SIZE)
                draw_w = TILE_SIZE;

            render_poly_ft4_z(
                tileset,
                x, y, (uint32_t)draw_w, (uint32_t)draw_h,
                level->bg_tile.u, level->bg_tile.v,
                128, 128, 128,
                level->bg_tile.flip_u, 0, Z_BG_COL);
        }
    }
}

static void render_background_fill(const DynamicLevel *level, int32_t start_y)
{
    if (start_y >= level->camera.viewport_h)
        return;

    if (level->use_background_color)
    {
        if (start_y < 0)
            start_y = 0;

        render_rect_z(
            0,
            start_y,
            level->camera.viewport_w,
            level->camera.viewport_h - start_y,
            level->background_color.r,
            level->background_color.g,
            level->background_color.b,
            Z_BG_COL);
        return;
    }

    if (level->use_bg_tile)
        render_background_tile_fill(level, start_y);
}

static void render_background_vertical_alternate(const DynamicLevel *level)
{
    int32_t y = 0;
    uint8_t texture_index = 0;

    while (y < level->camera.viewport_h)
    {
        uint16_t image_height = level->background[texture_index].image_height;

        if (image_height == 0)
            return;

        render_background_row(level, texture_index, -1, y, 64);
        y += image_height;
        texture_index ^= 1u;
    }
}

static void render_background_vertical_mosaic(const DynamicLevel *level)
{
    uint16_t image_height = level->background[0].image_height;

    if (image_height == 0)
        return;

    for (int32_t y = 0; y < level->camera.viewport_h; y += image_height)
        render_background_row(level, 0, -1, y, 0);
}

void level_render(const DynamicLevel *level)
{
    if (!level || !level->tileset)
        return;

    if (level->use_background_color || level->use_bg_tile)
    {
        uint32_t background_height = 0;

        if (level->background_count > 0)
        {
            for (uint8_t i = 0; i < level->background_count; i++)
            {
                if (level->background[i].image_height > background_height)
                    background_height = level->background[i].image_height;
            }
        }

        if (level->background_count == 0)
        {
            render_background_fill(level, 0);
        }
        else if (level->background_count == 1 ||
                level->background_count == 2)
        {
            if (level->background_count == 2 &&
                level->background_layout ==
                    BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC_VERTICAL_IMAGES)
            {
                background_height =
                    (uint32_t)level->background[0].image_height +
                    level->background[1].image_height;
            }
            else if (level->background_count == 2)
            {
                background_height = level->background[0].image_height;
                if (level->background[1].image_height > background_height)
                    background_height = level->background[1].image_height;
            }

            if (level->background_count != 2 ||
                level->background_layout != BACKGROUND_LAYOUT_VERTICAL_ALTERNATE)
            {
                render_background_fill(level, (int32_t)background_height);
            }
        }
    }

    /* 1. Imagen de fondo */
    if (level->background_count >= 1)
    {
        switch (level->background_count)
        {
        case 1:
            switch (level->background_layout)
            {
            case BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC:
                render_background_row(level, 0, -1, 0, 0);
                break;

            case BACKGROUND_LAYOUT_VERTICAL_MOSAIC:
                render_background_vertical_mosaic(level);
                break;

            default:
                render_background_row(level, 0, -1, 0, 64);
                break;
            }
            break;

        case 2:
            switch (level->background_layout)
            {
            case BACKGROUND_LAYOUT_HORIZONTAL_ALTERNATE:
                render_background_row(level, 0, 1, 0, 64);
                break;

            case BACKGROUND_LAYOUT_VERTICAL_ALTERNATE:
                render_background_vertical_alternate(level);
                break;

            case BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC_VERTICAL_IMAGES:
            default:
                render_background_row(level, 0, -1, 0, 64);
                render_background_row(
                    level,
                    1,
                    -1,
                    level->background[0].image_height,
                    64);
                break;
            }
            break;

        case 3:
        {
            int32_t lower_y = level->background[0].image_height;

            if (level->background[1].image_height > lower_y)
                lower_y = level->background[1].image_height;

            render_background_row(level, 0, 1, 0, 64);
            render_background_row(level, 2, -1, lower_y, 128);
            break;
        }

        default:
            break;
        }
    }

    int32_t cam_x = level->camera.x;
    int32_t cam_y = level->camera.y;
    CD_TEXTURE tim = *(level->tileset);

    /* 2. Tiles visibles del nivel (optimizado con shifts para TILE_SIZE=16) */
    int32_t start_col = cam_x >> 4;
    int32_t end_col = (cam_x + level->camera.viewport_w + 15) >> 4;
    int32_t start_row = cam_y >> 4;
    int32_t end_row = (cam_y + level->camera.viewport_h + 15) >> 4;

    if (start_col < 0)
        start_col = 0;
    if (end_col >= level->width)
        end_col = level->width - 1;
    if (start_row < 0)
        start_row = 0;
    if (end_row >= level->height)
        end_row = level->height - 1;

    for (int32_t ty = start_row; ty <= end_row; ty++)
    {
        int32_t screen_y = (ty << 4) - cam_y;

        for (int32_t tx = start_col; tx <= end_col; tx++)
        {
            const LevelTile *tile = level_tile_at_const(level, (uint16_t)tx, (uint16_t)ty);

            if (!tile->active)
                continue;

            int32_t screen_x = (tx << 4) - cam_x;

            render_poly_ft4_z(
                tim,
                screen_x, screen_y,
                TILE_SIZE, TILE_SIZE,
                tile->u, tile->v,
                128, 128, 128,
                tile->flip_u ^ (tile->orientation & TILE_ORIENTATION_HORIZONTAL),
                (tile->orientation & TILE_ORIENTATION_VERTICAL) != 0,
                tile->custom_z > 0 ? tile->custom_z :
                    (tile->collision_type == TILE_COLL_NONE ? Z_TL_TRANS : Z_TL_SOLID));
        }
    }

    /* 3. Elementos transparentes sin colision */
    for (uint8_t i = 0; i < level->element_count; i++)
    {
        const LevelElement *element = &level->elements[i];
        if (!element->active)
            continue;

        int32_t element_start_col = element->tx;
        int32_t element_end_col = (int32_t)element->tx + element->width_tiles - 1;
        int32_t element_start_row = element->ty;
        int32_t element_end_row = (int32_t)element->ty + element->height_tiles - 1;

        int32_t draw_start_col = start_col > element_start_col ? start_col : element_start_col;
        int32_t draw_end_col = end_col < element_end_col ? end_col : element_end_col;
        int32_t draw_start_row = start_row > element_start_row ? start_row : element_start_row;
        int32_t draw_end_row = end_row < element_end_row ? end_row : element_end_row;

        if (draw_start_col > draw_end_col || draw_start_row > draw_end_row)
            continue;

        for (int32_t ty = draw_start_row; ty <= draw_end_row; ty++)
        {
            for (int32_t tx = draw_start_col; tx <= draw_end_col; tx++)
            {
                render_rect_additive_z(
                    (tx << 4) - cam_x,
                    (ty << 4) - cam_y,
                    TILE_SIZE,
                    TILE_SIZE,
                    element->r,
                    element->g,
                    element->b,
                    Z_TL_DECOR);
            }
        }
    }

    /* 4. Renderizar puertas configuradas en el nivel */
    for (uint8_t i = 0; i < level->door_count; i++)
    {
        if (level->doors[i].active)
        {
            door_render_instance(level->doors[i].x, level->doors[i].y,
                                 cam_x, cam_y,
                                 level->doors[i].rotateu, level->doors[i].open,
                                 (uint8_t *)&level->doors[i].current_frame,
                                 (uint8_t *)&level->doors[i].timer);
        }
    }
}

uint16_t level_get_element_damage(const DynamicLevel *level,
                                  int32_t x, int32_t y,
                                  int32_t w, int32_t h,
                                  int32_t *out_source_x)
{
    if (!level || w <= 0 || h <= 0)
        return 0;

    uint16_t damage = 0;
    int32_t source_x = 0;

    for (uint8_t i = 0; i < level->element_count; i++)
    {
        const LevelElement *element = &level->elements[i];
        if (!element->active || element->damage == 0 ||
            element->damage <= damage)
            continue;

        int32_t element_x = element->tx << 4;
        int32_t element_y = element->ty << 4;
        int32_t element_w = element->width_tiles << 4;
        int32_t element_h = element->height_tiles << 4;

        if (x < element_x + element_w && x + w > element_x &&
            y < element_y + element_h && y + h > element_y)
        {
            damage = element->damage;
            source_x = element_x + (element_w >> 1);
        }
    }

    if (out_source_x && damage != 0)
        *out_source_x = source_x;

    return damage;
}

/* ========================================================================= */
/* COLISIONES                                                                */
/* ========================================================================= */

TileCollisionType level_get_tile_collision(const DynamicLevel *level, int32_t tx, int32_t ty)
{
    if (!level)
        return TILE_COLL_SOLID;
    if (tx < 0 || tx >= level->width || ty < 0 || ty >= level->height)
    {
        return TILE_COLL_SOLID; /* Fuera de limites cuenta como solido */
    }
    const LevelTile *tile =
    level_tile_at_const(level, (uint16_t)tx, (uint16_t)ty);
    return (TileCollisionType)tile->collision_type;
}

static bool level_get_base_stair_offset(TileCollisionType collision,
                                        int32_t offset, int32_t *out_offset)
{
    switch (collision)
    {
    case TILE_COLL_STAIR_LEFT:
        *out_offset = offset;
        return true;
    case TILE_COLL_STAIR_RIGHT:
        *out_offset = 15 - offset;
        return true;
    case TILE_COLL_SLOPE_LEFT_HIGH:
        *out_offset = offset >> 1;
        return true;
    case TILE_COLL_SLOPE_LEFT_LOW:
        *out_offset = 8 + (offset >> 1);
        return true;
    case TILE_COLL_SLOPE_RIGHT_HIGH:
        *out_offset = 7 - (offset >> 1);
        return true;
    case TILE_COLL_SLOPE_RIGHT_LOW:
        *out_offset = 15 - (offset >> 1);
        return true;
    default:
        return false;
    }
}

bool level_get_stair_surface_y(const DynamicLevel *level, int32_t x, int32_t feet_y, int32_t *out_floor_y)
{
    if (!level || !out_floor_y)
        return false;

    if (x < 0 || x >= (int32_t)level->pixel_width)
        return false;

    int32_t tx = x >> 4;
    int32_t offset_x = x & 15;

    int32_t center_ty = feet_y >> 4;

    /* Comprobar exclusivamente si el tile en tx es escalera */
    for (int32_t dty = -2; dty <= 2; dty++)
    {
        int32_t ty = center_ty + dty;
        if (ty < 0 || ty >= level->height)
            continue;

        const LevelTile *tile = level_tile_at_const(level, (uint16_t)tx, (uint16_t)ty);
        int32_t surface_offset;
        bool flip_u =
            tile->flip_u ^
            ((tile->orientation & TILE_ORIENTATION_HORIZONTAL) != 0);
        bool flip_v =
            (tile->orientation & TILE_ORIENTATION_VERTICAL) != 0;

        if (level_get_base_stair_offset(
                (TileCollisionType)tile->collision_type,
                flip_u ? 15 - offset_x : offset_x,
                &surface_offset))
        {
            *out_floor_y = (ty << 4) +
                (flip_v ? 15 - surface_offset : surface_offset);
            return true;
        }
    }

    return false;
}

bool level_point_is_solid(const DynamicLevel *level, int32_t world_x, int32_t world_y)
{
    if (!level)
        return true;

    if (world_x < 0 || world_x >= (int32_t)level->pixel_width ||
        world_y < 0 || world_y >= (int32_t)level->pixel_height)
    {
        return true;
    }

    int32_t tx = world_x >> 4;
    int32_t ty = world_y >> 4;

    return level_get_tile_collision(level, tx, ty) == TILE_COLL_SOLID;
}

bool level_check_box_collision(const DynamicLevel *level, int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (!level)
        return true;

    /* Fuera de limites */
    if (x < 0 || (x + w) > (int32_t)level->pixel_width ||
        y < 0 || (y + h) > (int32_t)level->pixel_height)
    {
        return true;
    }

    int32_t start_tx = x >> 4;
    int32_t end_tx = (x + w - 1) >> 4;
    int32_t start_ty = y >> 4;
    int32_t end_ty = (y + h - 1) >> 4;

    for (int32_t ty = start_ty; ty <= end_ty; ty++)
    {
        for (int32_t tx = start_tx; tx <= end_tx; tx++)
        {
            if (level_get_tile_collision(level, tx, ty) == TILE_COLL_SOLID)
            {
                return true;
            }
        }
    }

    return false;
}

void level_resolve_entity_collision(const DynamicLevel *level,
                                    int32_t *io_x, int32_t *io_y,
                                    int32_t *io_vx, int32_t *io_vy,
                                    int32_t w, int32_t h,
                                    int32_t ignored_oneway_ty,
                                    bool *is_grounded)
{
    if (!level || !io_x || !io_y || !io_vx || !io_vy)
        return;

    int32_t x = *io_x;
    int32_t y = *io_y;
    int32_t vx = *io_vx;
    int32_t vy = *io_vy;
    bool grounded = false;

    /* 1. Limites estrictos del mapa */
    int32_t max_x = (int32_t)level->pixel_width - w;
    int32_t max_y = (int32_t)level->pixel_height - h;

    /* 2. Movimiento horizontal y resolucion contra paredes */
    int32_t new_x = x + vx;
    if (new_x < 0)
    {
        new_x = 0;
        vx = 0;
    }
    else if (new_x > max_x)
    {
        new_x = max_x;
        vx = 0;
    }

    /* Verificamos si la nueva posicion X colisiona con solidos
     * Dejamos margen en Y para evitar falsos positivos con piso/techo y escalones */
    int32_t foot_center_x = x + (w / 2);
    int32_t dummy_stair_y = 0;
    bool on_stair = level_get_stair_surface_y(level, foot_center_x, y + h, &dummy_stair_y);

    if (vx > 0)
    {
        /* Movimiento hacia la derecha */
        int32_t check_tx = (new_x + w - 1) >> 4;
        int32_t start_ty = (y + 2) >> 4;
        int32_t end_ty = (on_stair ? (y + h - 18) : (y + h - 6)) >> 4;
        if (end_ty < start_ty)
            end_ty = start_ty;
        bool hit_wall = false;

        for (int32_t ty = start_ty; ty <= end_ty; ty++)
        {
            TileCollisionType coll = level_get_tile_collision(level, check_tx, ty);
            if (coll == TILE_COLL_SOLID)
            {
                hit_wall = true;
                break;
            }
        }

        if (hit_wall)
        {
            new_x = (check_tx << 4) - w;
            vx = 0;
        }
    }
    else if (vx < 0)
    {
        /* Movimiento hacia la izquierda */
        int32_t check_tx = new_x >> 4;
        int32_t start_ty = (y + 2) >> 4;
        int32_t end_ty = (on_stair ? (y + h - 18) : (y + h - 6)) >> 4;
        if (end_ty < start_ty)
            end_ty = start_ty;
        bool hit_wall = false;

        for (int32_t ty = start_ty; ty <= end_ty; ty++)
        {
            TileCollisionType coll = level_get_tile_collision(level, check_tx, ty);
            if (coll == TILE_COLL_SOLID)
            {
                hit_wall = true;
                break;
            }
        }

        if (hit_wall)
        {
            new_x = (check_tx + 1) << 4;
            vx = 0;
        }
    }
    x = new_x;

    /* 3. Movimiento vertical y resolucion contra techo y piso/plataformas */
    int32_t new_y = y + vy;
    if (new_y < 0)
    {
        new_y = 0;
        vy = 0;
    }
    else if (new_y > max_y)
    {
        new_y = max_y;
        vy = 0;
        grounded = true;
    }

    /* Margen en X para chequear colisiones verticales y no atorarse en esquinas de tiles */
    int32_t start_tx = (x + 4) >> 4;
    int32_t end_tx = (x + w - 5) >> 4;
    if (end_tx < start_tx)
        end_tx = start_tx;

    if (vy < 0)
    {
        /* Moviendose hacia arriba: colision contra techo */
        int32_t check_ty = new_y >> 4;
        bool hit_ceiling = false;

        for (int32_t tx = start_tx; tx <= end_tx; tx++)
        {
            if (level_get_tile_collision(level, tx, check_ty) == TILE_COLL_SOLID)
            {
                hit_ceiling = true;
                break;
            }
        }

        if (hit_ceiling)
        {
            new_y = (check_ty + 1) << 4;
            vy = 0;
        }
    }
    else
    {
        /* Cayendo o en el suelo (vy >= 0): colision contra piso o plataforma one-way */
        int32_t old_feet_y = y + h - 1;
        int32_t new_feet_y = new_y + h - 1;
        int32_t check_ty = new_feet_y >> 4;
        bool hit_floor = false;

        for (int32_t tx = start_tx; tx <= end_tx; tx++)
        {
            TileCollisionType coll = level_get_tile_collision(level, tx, check_ty);

            if (coll == TILE_COLL_SOLID)
            {
                hit_floor = true;
                break;
            }
            else if (coll == TILE_COLL_ONEWAY && check_ty != ignored_oneway_ty)
            {
                /* Para plataformas semi-solidas (one-way), solo colisionamos si los pies
                 * del personaje estaban en o por encima del borde superior de la plataforma
                 * en el frame previo */
                int32_t plat_top_y = check_ty << 4;
                if (old_feet_y <= plat_top_y + 4 && new_feet_y >= plat_top_y)
                {
                    hit_floor = true;
                    break;
                }
            }
        }

        /* Deteccion y aterrizaje en escaleras en 45 grados */
        int32_t foot_center_x = x + (w / 2);
        int32_t stair_y = 0;
        if (level_get_stair_surface_y(level, foot_center_x, new_feet_y, &stair_y))
        {
            /* Si los pies cruzaron o estan sobre la superficie de la rampa */
            if (new_feet_y >= stair_y - 4 && old_feet_y <= stair_y + 12)
            {
                new_y = stair_y - h;
                vy = 0;
                grounded = true;
                hit_floor = true;
            }
        }

        /* Si aterrizó en una escalera o venía de una rampa, NO colisionar con piso plano debajo */
        if (!grounded && hit_floor)
        {
            new_y = (check_ty << 4) - h;
            vy = 0;
            grounded = true;
        }
    }

    if (!grounded && vy >= 0)
    {
        int32_t support_y = new_y + h;

        /* Los pies deben estar justo sobre el borde superior de un tile. */
        if ((support_y & 15) == 0)
        {
            int32_t support_ty = support_y >> 4;

            for (int32_t tx = start_tx; tx <= end_tx; tx++)
            {
                TileCollisionType coll =
                    level_get_tile_collision(level, tx, support_ty);

                if (coll == TILE_COLL_SOLID || (coll == TILE_COLL_ONEWAY && support_ty != ignored_oneway_ty))
                {
                    grounded = true;
                    break;
                }
            }
        }
        else
        {
            /* Si los pies están dentro de 1 o 2 px por encima del piso plano (por ejemplo al salir
             * de una rampa), ajustar suavemente al piso plano para no perder el suelo */
            int32_t next_support_ty = (support_y + 2) >> 4;
            int32_t floor_top = next_support_ty << 4;
            if (support_y >= floor_top - 2 && support_y < floor_top)
            {
                for (int32_t tx = start_tx; tx <= end_tx; tx++)
                {
                    TileCollisionType coll =
                        level_get_tile_collision(level, tx, next_support_ty);

                    if (coll == TILE_COLL_SOLID || (coll == TILE_COLL_ONEWAY && next_support_ty != ignored_oneway_ty))
                    {
                        grounded = true;
                        new_y = floor_top - h;
                        break;
                    }
                }
            }
        }

        /* Soporte si los pies estan directamente sobre una superficie de escalera */
        if (!grounded)
        {
            int32_t foot_center_x = x + (w / 2);
            int32_t stair_y = 0;
            if (level_get_stair_surface_y(level, foot_center_x, support_y, &stair_y))
            {
                if (support_y >= stair_y - 6 && support_y <= stair_y + 6)
                {
                    grounded = true;
                    new_y = stair_y - h;
                }
            }
        }
    }

    y = new_y;

    *io_x = x;
    *io_y = y;
    *io_vx = vx;
    *io_vy = vy;
    if (is_grounded)
        *is_grounded = grounded;
}
