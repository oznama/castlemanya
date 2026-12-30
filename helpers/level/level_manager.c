#include <stdio.h>
#include <string.h>

#include "level_manager.h"
#include "../collisions.h"
#include "../../engine/audio.h"
#include "../../gameplay/many.h"
#include "../../gameplay/zombie.h"
#include "../../gameplay/merman.h"
#include "../../gameplay/flying_demon.h"
#include "../../gameplay/ground_enemy.h"
#include "../../gameplay/iori.h"
#include "../../gameplay/oziel.h"
#include "../../graphics/graphic.h"
#include "../../helpers/utils.h"
#include "../../ui/event_banner.h"
#include "../../world/level_config.h"

#include "../../world/level01.h"
#include "../../world/level02.h"
#include "../../world/level03.h"
#include "../../world/level04.h"
#include "../../world/level07.h"
#include "../../gameplay/event_system.h"

/* Nivel dinámico alojado estáticamente en memoria BSS (evita ~8.5KB en el stack) */
static DynamicLevel s_current_level;
static LEVEL_DATA s_current_room_data;
static uint8_t s_current_room_level;
static uint8_t s_current_room_index;
static LevelProgress s_level_progress;

/* Caché de texturas para evitar lecturas redundantes del CD */
static CD_TEXTURE s_tileset_tim;
static char s_cached_tilename[24] = "";
static CD_TEXTURE s_background_tim[BACKGROUND_MAX];
static uint8_t s_background_count = 0;
static uint8_t s_cached_level = 0;

#define OPENING_ANIMATION_STEPS 12
#define OPENING_ANIMATION_TICK_FRAMES 3
#define OPENING_REQUESTS_MAX ((LEVEL_BORDER_SIDE_WALL_RIGHT + 1) * LEVEL_MAX_OPENINGS)

typedef struct
{
    uint8_t active;
    LevelBorderSide side;
    uint8_t opening_index;
    uint8_t step;
    uint8_t timer;
    uint8_t target_active;
    uint16_t hidden_positions;
} LevelOpeningAnimation;

typedef struct
{
    LevelBorderSide side;
    uint8_t opening_index;
    uint8_t active;
} LevelOpeningRequest;

static LevelOpeningAnimation s_opening_animation;
static uint8_t s_opening_zone_inside[LEVEL_BORDER_SIDE_WALL_RIGHT + 1][LEVEL_MAX_OPENINGS];
static LevelOpeningRequest s_opening_requests[OPENING_REQUESTS_MAX];
static uint8_t s_opening_request_count;

/* Texturas base de tema por defecto (almacenadas como constante estática) */
static const LevelThemeTextures s_default_theme = {
    .floor_tile = {.u = 0, .v = 0, .collision = TILE_COLL_SOLID},
    .filled_tile = {.u = 0, .v = 16, .collision = TILE_COLL_SOLID},
    .wall_tile = {.u = 32, .v = 0, .collision = TILE_COLL_SOLID},
    .ceiling_tile = {.u = 16, .v = 0, .collision = TILE_COLL_SOLID},
    .pltfrme_tile = {.u = 16, .v = 16, .collision = TILE_COLL_ONEWAY},
    .pltfrmf_tile = {.u = 32, .v = 16, .collision = TILE_COLL_ONEWAY},
    .hille_tile = {.u = 48, .v = 32, .collision = TILE_COLL_SOLID},
    .hillef1_tile = {.u = 48, .v = 48, .collision = TILE_COLL_SOLID},
    .hillef2_tile = {.u = 16, .v = 48, .collision = TILE_COLL_SOLID},
    .hillf_tile = {.u = 32, .v = 32, .collision = TILE_COLL_SOLID},
    .hillb_tile = {.u = 32, .v = 48, .collision = TILE_COLL_NONE, .custom_z = Z_TL_SOLID},
    .stairway_tile = {.u = 0, .v = 32, .collision = TILE_COLL_STAIR_LEFT},
    .stairwayf_tile = {.u = 16, .v = 32, .collision = TILE_COLL_SOLID},
    .stairwayb_tile = {.u = 0, .v = 48, .collision = TILE_COLL_NONE, .custom_z = Z_TL_SOLID},
    .slopel_tile = {.u = 64, .v = 32, .collision = TILE_COLL_SLOPE_LEFT_LOW},
    .slopeh_tile = {.u = 80, .v = 48, .collision = TILE_COLL_SLOPE_LEFT_HIGH},
    .slopef_tile = {.u = 64, .v = 48, .collision = TILE_COLL_SOLID},
    .innercorner_tile = {.u = 80, .v = 32, .collision = TILE_COLL_SOLID},
    .bg_tile = {.u = 48, .v = 0, .collision = TILE_COLL_NONE},
    .use_bg_tile = 1
};



const LevelThemeTextures *level_manager_get_default_theme(void)
{
    return &s_default_theme;
}

DynamicLevel *level_manager_get_current_level(void)
{
    return &s_current_level;
}

static void level_manager_apply_background_color(
    const LEVEL_WORLD *level_info,
    const LEVEL_DATA *room_data)
{
    if (room_data->use_background_color)
    {
        level_set_background_color(
            &s_current_level,
            room_data->background_color);
    }
    else if (level_info->use_background_color)
    {
        level_set_background_color(
            &s_current_level,
            level_info->background_color);
    }
}

Enemy *level_manager_get_current_enemies(uint8_t *out_count)
{
    if (out_count)
    {
        *out_count = MAX_ROOM_ENEMIES;
    }
    return s_current_room_data.enemies;
}

uint8_t level_manager_progress_has(uint16_t progress_id)
{
    return level_progress_has(&s_level_progress, progress_id);
}

void level_manager_progress_set(uint16_t progress_id)
{
    level_progress_set(&s_level_progress, progress_id);
}

void level_manager_progress_clear(uint16_t progress_id)
{
    level_progress_clear(&s_level_progress, progress_id);
}

static BorderOpening *level_manager_get_openings(
    LevelSkipBorder *border, LevelBorderSide side, uint8_t *count)
{
    if (!border || !count)
        return NULL;

    switch (side)
    {
    case LEVEL_BORDER_SIDE_FLOOR:
        *count = border->floor_openings_count;
        return border->floor_openings;
    case LEVEL_BORDER_SIDE_CEILING:
        *count = border->ceiling_openings_count;
        return border->ceiling_openings;
    case LEVEL_BORDER_SIDE_WALL_LEFT:
        *count = border->wall_left_openings_count;
        return border->wall_left_openings;
    case LEVEL_BORDER_SIDE_WALL_RIGHT:
        *count = border->wall_right_openings_count;
        return border->wall_right_openings;
    default:
        return NULL;
    }
}

static const BorderOpening *level_manager_get_const_openings(
    const LevelSkipBorder *border, LevelBorderSide side, uint8_t *count)
{
    if (!border || !count)
        return NULL;

    switch (side)
    {
    case LEVEL_BORDER_SIDE_FLOOR:
        *count = border->floor_openings_count;
        return border->floor_openings;
    case LEVEL_BORDER_SIDE_CEILING:
        *count = border->ceiling_openings_count;
        return border->ceiling_openings;
    case LEVEL_BORDER_SIDE_WALL_LEFT:
        *count = border->wall_left_openings_count;
        return border->wall_left_openings;
    case LEVEL_BORDER_SIDE_WALL_RIGHT:
        *count = border->wall_right_openings_count;
        return border->wall_right_openings;
    default:
        return NULL;
    }
}

static int level_manager_apply_opening_progress(LevelSkipBorder *border)
{
    for (LevelBorderSide side = LEVEL_BORDER_SIDE_FLOOR;
         side <= LEVEL_BORDER_SIDE_WALL_RIGHT;
         side++)
    {
        uint8_t count = 0;
        BorderOpening *openings = level_manager_get_openings(border, side, &count);
        if (!openings || count > LEVEL_MAX_OPENINGS)
            return -1;

        for (uint8_t i = 0; i < count; i++)
        {
            if (openings[i].progress_id > LEVEL_PROGRESS_MAX_ID)
                return -1;
        }
    }

    for (LevelBorderSide side = LEVEL_BORDER_SIDE_FLOOR;
         side <= LEVEL_BORDER_SIDE_WALL_RIGHT;
         side++)
    {
        uint8_t count = 0;
        BorderOpening *openings = level_manager_get_openings(border, side, &count);
        for (uint8_t i = 0; i < count; i++)
        {
            if (openings[i].progress_id != LEVEL_PROGRESS_ID_NONE &&
                level_manager_progress_has(openings[i].progress_id))
            {
                openings[i].active = !openings[i].active;
            }
        }
    }

    return 0;
}

static void level_manager_rebuild_current_room_geometry(void)
{
    LevelCamera camera = s_current_level.camera;
    CD_TEXTURE backgrounds[BACKGROUND_MAX];
    LevelDoor doors[LEVEL_MAX_DOORS];
    uint8_t background_count = s_current_level.background_count;
    BackgroundLayout background_layout = s_current_level.background_layout;
    uint8_t door_count = s_current_level.door_count;

    memcpy(backgrounds, s_current_level.background, sizeof(backgrounds));
    memcpy(doors, s_current_level.doors, sizeof(doors));

    level_generate_base(
        &s_current_level,
        s_current_room_data.width_tiles,
        s_current_room_data.height_tiles,
        s_current_room_data.level_orientation,
        &s_tileset_tim,
        &s_default_theme,
        s_current_room_data.skip_border);
    level_manager_apply_background_color(
        LEVELS_INFO[s_current_room_level - 1],
        &s_current_room_data);
    level_draw(s_current_room_level, s_current_room_index, &s_current_level, &s_default_theme);

    memcpy(s_current_level.background, backgrounds, sizeof(backgrounds));
    s_current_level.background_count = background_count;
    s_current_level.background_layout = background_layout;
    memcpy(s_current_level.doors, doors, sizeof(doors));
    s_current_level.door_count = door_count;
    s_current_level.camera = camera;
}

static uint8_t level_manager_player_overlaps_closed_opening(
    LevelBorderSide side, const BorderOpening *opening, const LevelSkipBorder *border)
{
    int32_t opening_x;
    int32_t opening_y;
    int32_t opening_width;
    int32_t opening_height;

    if ((side == LEVEL_BORDER_SIDE_FLOOR && border->skip_floor) ||
        (side == LEVEL_BORDER_SIDE_CEILING && border->skip_ceiling) ||
        (side == LEVEL_BORDER_SIDE_WALL_LEFT && border->skip_wall_left) ||
        (side == LEVEL_BORDER_SIDE_WALL_RIGHT && border->skip_wall_right))
    {
        return 0;
    }

    switch (side)
    {
    case LEVEL_BORDER_SIDE_FLOOR:
        opening_x = (int32_t)opening->start * TILE_SIZE;
        opening_y = (int32_t)s_current_level.pixel_height - (3 * TILE_SIZE);
        opening_width = (int32_t)opening->size * TILE_SIZE;
        opening_height = 3 * TILE_SIZE;
        break;
    case LEVEL_BORDER_SIDE_CEILING:
        opening_x = (int32_t)opening->start * TILE_SIZE;
        opening_y = 0;
        opening_width = (int32_t)opening->size * TILE_SIZE;
        opening_height = TILE_SIZE;
        break;
    case LEVEL_BORDER_SIDE_WALL_LEFT:
        opening_x = 0;
        opening_y = (int32_t)opening->start * TILE_SIZE;
        opening_width = 2 * TILE_SIZE;
        opening_height = (int32_t)opening->size * TILE_SIZE;
        break;
    case LEVEL_BORDER_SIDE_WALL_RIGHT:
        opening_x = (int32_t)s_current_level.pixel_width - (2 * TILE_SIZE);
        opening_y = (int32_t)opening->start * TILE_SIZE;
        opening_width = 2 * TILE_SIZE;
        opening_height = (int32_t)opening->size * TILE_SIZE;
        break;
    default:
        return 0;
    }

    MANY_OBJECT *many_ptr = many_get_instance();
    return check_collision_box_int(
        many_ptr->x,
        (int32_t)(many_ptr->y >> 8),
        MANY_COLLISION_WIDTH,
        MANY_COLLISION_HEIGHT,
        opening_x,
        opening_y,
        opening_width,
        opening_height);
}

static uint8_t level_manager_border_side_skipped(
    const LevelSkipBorder *border, LevelBorderSide side)
{
    switch (side)
    {
    case LEVEL_BORDER_SIDE_FLOOR:
        return border->skip_floor;
    case LEVEL_BORDER_SIDE_CEILING:
        return border->skip_ceiling;
    case LEVEL_BORDER_SIDE_WALL_LEFT:
        return border->skip_wall_left;
    case LEVEL_BORDER_SIDE_WALL_RIGHT:
        return border->skip_wall_right;
    default:
        return 1;
    }
}

static LEVEL_DATA *level_manager_get_current_room_data(uint8_t currentLevel, uint8_t currentRoom)
{
    if (currentLevel != s_current_room_level || currentRoom != s_current_room_index)
        return NULL;

    return &s_current_room_data;
}

int level_manager_set_progress_state(const LevelProgress *progress)
{
    if (!progress)
        return -1;

    memcpy(&s_level_progress, progress, sizeof(s_level_progress));
    return 0;
}

int level_manager_get_progress_state(LevelProgress *progress)
{
    if (!progress)
        return -1;

    memcpy(progress, &s_level_progress, sizeof(s_level_progress));
    return 0;
}

int level_manager_set_opening_active(uint8_t level, uint8_t room, LevelBorderSide side,
                                     uint8_t opening_index, uint8_t active)
{
    if (level < 1 || level > LEVELS_COUNT || active > 1)
        return -1;

    const LEVEL_WORLD *level_info = LEVELS_INFO[level - 1];
    if (room < 1 || room > level_info->rooms)
        return -1;

    const LevelSkipBorder *base_border = &level_info->level_data[room - 1].skip_border;
    uint8_t opening_count = 0;
    const BorderOpening *base_openings =
        level_manager_get_const_openings(base_border, side, &opening_count);
    if (!base_openings || opening_count > LEVEL_MAX_OPENINGS || opening_index >= opening_count)
        return -1;

    const BorderOpening *base_opening = &base_openings[opening_index];
    if (base_opening->progress_id > LEVEL_PROGRESS_MAX_ID)
        return -1;

    uint8_t is_current_room = (level == s_current_room_level && room == s_current_room_index);
    BorderOpening *runtime_opening = NULL;
    uint8_t current_active = base_opening->active;
    if (is_current_room)
    {
        uint8_t runtime_count = 0;
        BorderOpening *runtime_openings =
            level_manager_get_openings(&s_current_room_data.skip_border, side, &runtime_count);
        if (!runtime_openings || opening_index >= runtime_count)
            return -1;

        runtime_opening = &runtime_openings[opening_index];
        current_active = runtime_opening->active;
        if (!active && runtime_opening->active &&
            level_manager_player_overlaps_closed_opening(side, runtime_opening, base_border))
        {
            return -1;
        }
    }
    else if (base_opening->progress_id == LEVEL_PROGRESS_ID_NONE)
    {
        return -1;
    }

    if (!is_current_room && level_manager_progress_has(base_opening->progress_id))
        current_active = !current_active;

    if (active == current_active)
        return 0;

    if (level_manager_border_side_skipped(base_border, side))
        return -1;

    if (base_opening->progress_id != LEVEL_PROGRESS_ID_NONE)
    {
        if (active != base_opening->active)
            level_manager_progress_set(base_opening->progress_id);
        else
            level_manager_progress_clear(base_opening->progress_id);
    }

    if (runtime_opening && runtime_opening->active != active)
    {
        runtime_opening->active = active;
        level_manager_rebuild_current_room_geometry();
    }

    return 0;
}

int level_manager_request_opening_state(
    uint8_t level,
    uint8_t room,
    LevelBorderSide side,
    uint8_t opening_index,
    uint8_t active)
{
    uint8_t opening_count = 0;
    BorderOpening *openings;

    if (active > 1 ||
        level != s_current_room_level ||
        room != s_current_room_index ||
        side < LEVEL_BORDER_SIDE_FLOOR ||
        side > LEVEL_BORDER_SIDE_WALL_RIGHT)
    {
        return -1;
    }

    openings = level_manager_get_openings(
        &s_current_room_data.skip_border,
        side,
        &opening_count);

    if (!openings ||
        opening_count > LEVEL_MAX_OPENINGS ||
        opening_index >= opening_count ||
        level_manager_border_side_skipped(
            &s_current_room_data.skip_border, side))
    {
        return -1;
    }

    if (openings[opening_index].progress_id == LEVEL_PROGRESS_ID_NONE ||
        openings[opening_index].progress_id > LEVEL_PROGRESS_MAX_ID)
    {
        return -1;
    }

    for (uint8_t i = 0; i < s_opening_request_count; i++)
    {
        LevelOpeningRequest *request = &s_opening_requests[i];

        if (request->side == side &&
            request->opening_index == opening_index)
        {
            request->active = active;
            return 0;
        }
    }

    if (s_opening_animation.active &&
        s_opening_animation.side == side &&
        s_opening_animation.opening_index == opening_index)
    {
        return s_opening_animation.target_active == active ? 0 : -1;
    }

    if (openings[opening_index].active == active)
        return 0;

    if (s_opening_request_count >= OPENING_REQUESTS_MAX)
        return -1;

    s_opening_requests[s_opening_request_count].side = side;
    s_opening_requests[s_opening_request_count].opening_index = opening_index;
    s_opening_requests[s_opening_request_count].active = active;
    s_opening_request_count++;

    return 0;
}

static LevelTile *level_manager_get_runtime_tile(uint16_t tx, uint16_t ty)
{
    if (tx >= s_current_level.width || ty >= s_current_level.height)
        return NULL;

    if (s_current_level.level_orientation == LEVEL_VERTICAL)
        return &s_current_level.tiles[tx][ty];

    return &s_current_level.tiles[ty][tx];
}

static uint16_t level_manager_opening_thickness(LevelBorderSide side)
{
    uint16_t thickness;

    switch (side)
    {
    case LEVEL_BORDER_SIDE_FLOOR:
        thickness = 3;
        break;
    case LEVEL_BORDER_SIDE_CEILING:
        thickness = 1;
        break;
    case LEVEL_BORDER_SIDE_WALL_LEFT:
    case LEVEL_BORDER_SIDE_WALL_RIGHT:
        thickness = 2;
        break;
    default:
        return 0;
    }

    uint16_t limit =
        (side == LEVEL_BORDER_SIDE_FLOOR ||
         side == LEVEL_BORDER_SIDE_CEILING)
            ? s_current_level.height
            : s_current_level.width;

    return thickness < limit ? thickness : limit;
}

static void level_manager_hide_opening_positions(
    const BorderOpening *opening,
    LevelBorderSide side,
    uint16_t from,
    uint16_t to)
{
    uint16_t thickness = level_manager_opening_thickness(side);

    for (uint16_t pos = from; pos < to; pos++)
    {
        /* La pared sube desde abajo; piso/techo se revelan de derecha a izquierda. */
        uint16_t axis = opening->start + opening->size - 1 - pos;

        for (uint16_t depth = 0; depth < thickness; depth++)
        {
            uint16_t tx;
            uint16_t ty;

            switch (side)
            {
            case LEVEL_BORDER_SIDE_FLOOR:
                tx = axis;
                ty = s_current_level.height - 1 - depth;
                break;
            case LEVEL_BORDER_SIDE_CEILING:
                tx = axis;
                ty = depth;
                break;
            case LEVEL_BORDER_SIDE_WALL_LEFT:
                tx = depth;
                ty = axis;
                break;
            case LEVEL_BORDER_SIDE_WALL_RIGHT:
                tx = s_current_level.width - 1 - depth;
                ty = axis;
                break;
            default:
                return;
            }

            LevelTile *tile = level_manager_get_runtime_tile(tx, ty);
            if (tile)
            {
                /* active solo controla el render; collision_type se conserva. */
                tile->active = 0;
            }
        }
    }
}

static void level_manager_show_opening_positions(
    const BorderOpening *opening,
    LevelBorderSide side,
    uint16_t from,
    uint16_t to)
{
    uint16_t thickness = level_manager_opening_thickness(side);

    for (uint16_t pos = from; pos < to; pos++)
    {
        uint16_t axis = opening->start + opening->size - 1 - pos;

        for (uint16_t depth = 0; depth < thickness; depth++)
        {
            uint16_t tx;
            uint16_t ty;

            switch (side)
            {
            case LEVEL_BORDER_SIDE_FLOOR:
                tx = axis;
                ty = s_current_level.height - 1 - depth;
                break;
            case LEVEL_BORDER_SIDE_CEILING:
                tx = axis;
                ty = depth;
                break;
            case LEVEL_BORDER_SIDE_WALL_LEFT:
                tx = depth;
                ty = axis;
                break;
            case LEVEL_BORDER_SIDE_WALL_RIGHT:
                tx = s_current_level.width - 1 - depth;
                ty = axis;
                break;
            default:
                return;
            }

            LevelTile *tile = level_manager_get_runtime_tile(tx, ty);
            if (tile)
                tile->active = 1;
        }
    }
}

static int level_manager_begin_opening_animation(
    LevelBorderSide side,
    uint8_t opening_index,
    const BorderOpening *opening,
    uint8_t target_active)
{
    if (!opening ||
        target_active > 1 ||
        opening->active == target_active ||
        opening->size == 0)
    {
        return -1;
    }

    if (level_manager_border_side_skipped(
            &s_current_room_data.skip_border, side))
    {
        return -1;
    }

    uint16_t axis_limit =
        (side == LEVEL_BORDER_SIDE_FLOOR ||
         side == LEVEL_BORDER_SIDE_CEILING)
            ? s_current_level.width
            : s_current_level.height;

    if (opening->start >= axis_limit ||
        opening->size > axis_limit - opening->start)
    {
        return -1;
    }

    memset(&s_opening_animation, 0, sizeof(s_opening_animation));
    s_opening_animation.active = 1;
    s_opening_animation.side = side;
    s_opening_animation.opening_index = opening_index;
    s_opening_animation.target_active = target_active;

    if (!target_active)
    {
        if (level_manager_set_opening_active(
                s_current_room_level,
                s_current_room_index,
                side,
                opening_index,
                0) != 0)
        {
            memset(&s_opening_animation, 0, sizeof(s_opening_animation));
            return -1;
        }

        level_manager_hide_opening_positions(
            opening, side, 0, opening->size);
        s_opening_animation.hidden_positions = opening->size;
    }
    audio_play_sfx(AUDIO_SFX_STONE_PUSH, SPEED_1X);
    return 0;
}

static void level_manager_remove_opening_request(uint8_t index)
{
    for (uint8_t i = index; i + 1 < s_opening_request_count; i++)
        s_opening_requests[i] = s_opening_requests[i + 1];

    if (s_opening_request_count > 0)
        s_opening_request_count--;
}

static uint8_t level_manager_start_pending_opening(
    const MANY_OBJECT *many_ptr)
{
    const LEVEL_WORLD *level_info =
        LEVELS_INFO[s_current_room_level - 1];
    const LevelSkipBorder *base_border =
        &level_info->level_data[s_current_room_index - 1].skip_border;

    for (uint8_t i = 0; i < s_opening_request_count;)
    {
        LevelOpeningRequest request = s_opening_requests[i];
        uint8_t opening_count = 0;
        BorderOpening *openings = level_manager_get_openings(
            &s_current_room_data.skip_border,
            request.side,
            &opening_count);

        if (!openings ||
            request.opening_index >= opening_count ||
            opening_count > LEVEL_MAX_OPENINGS)
        {
            printf("Error: solicitud de abertura pendiente invalida\n");
            level_manager_remove_opening_request(i);
            continue;
        }

        BorderOpening *opening = &openings[request.opening_index];

        if (opening->active == request.active)
        {
            level_manager_remove_opening_request(i);
            continue;
        }

        if (!request.active &&
            level_manager_player_overlaps_closed_opening(
                request.side, opening, base_border))
        {
            i++;
            continue;
        }

        if (level_manager_begin_opening_animation(
                request.side,
                request.opening_index,
                opening,
                request.active) != 0)
        {
            printf("Error: no se pudo iniciar la animacion de abertura\n");
            level_manager_remove_opening_request(i);
            continue;
        }

        level_manager_remove_opening_request(i);
        return 1;
    }

    (void)many_ptr;
    return 0;
}

static uint8_t level_manager_advance_opening_animation(void)
{
    LevelOpeningAnimation *animation = &s_opening_animation;
    uint8_t count = 0;
    BorderOpening *openings = level_manager_get_openings(
        &s_current_room_data.skip_border, animation->side, &count);

    if (!openings || animation->opening_index >= count)
    {
        printf("Error: estado de animacion de abertura invalido\n");
        memset(animation, 0, sizeof(*animation));
        level_manager_rebuild_current_room_geometry();
        return 0;
    }

    BorderOpening *opening = &openings[animation->opening_index];

    animation->timer++;
    if (animation->timer < OPENING_ANIMATION_TICK_FRAMES)
        return 1;

    animation->timer = 0;
    animation->step++;

    uint16_t progress = (uint16_t)(
        ((uint32_t)opening->size * animation->step) /
        OPENING_ANIMATION_STEPS);

    if (animation->target_active)
    {
        level_manager_hide_opening_positions(
            opening,
            animation->side,
            animation->hidden_positions,
            progress);
        animation->hidden_positions = progress;
    }
    else
    {
        uint16_t visible_before =
            opening->size - animation->hidden_positions;

        level_manager_show_opening_positions(
            opening,
            animation->side,
            visible_before,
            progress);
        animation->hidden_positions = opening->size - progress;
    }

    if (animation->step < OPENING_ANIMATION_STEPS)
        return 1;

    if (animation->target_active &&
        level_manager_set_opening_active(
            s_current_room_level,
            s_current_room_index,
            animation->side,
            animation->opening_index,
            1) != 0)
    {
        printf("Error: no se pudo completar la apertura de la puerta\n");
        level_manager_rebuild_current_room_geometry();
    }

    memset(animation, 0, sizeof(*animation));
    return 0;
}

uint8_t level_manager_update_opening_activations(
    const MANY_OBJECT *many_ptr,
    const char **out_message,
    uint16_t *out_opening_id)
{
    if (out_message)
        *out_message = NULL;
    if (out_opening_id)
        *out_opening_id = 0;

    if (!many_ptr || s_current_room_level == 0 || s_current_room_index == 0)
        return 0;

    if (s_opening_animation.active)
        return level_manager_advance_opening_animation();

    if (level_manager_start_pending_opening(many_ptr))
        return level_manager_advance_opening_animation();

    int32_t many_center_x = (int32_t)many_ptr->x + MANY_COLLISION_WIDTH / 2;
    int32_t many_center_y = (int32_t)(many_ptr->y >> 8) + MANY_COLLISION_HEIGHT / 2;

    for (LevelBorderSide side = LEVEL_BORDER_SIDE_FLOOR; side <= LEVEL_BORDER_SIDE_WALL_RIGHT; side++)
    {
        uint8_t count = 0;
        BorderOpening *openings = level_manager_get_openings(&s_current_room_data.skip_border, side, &count);

        if (!openings || count > LEVEL_MAX_OPENINGS)
            continue;

        for (uint8_t i = 0; i < count; i++)
        {
            BorderOpening *opening = &openings[i];

            if (!opening->activation_enabled || opening->active)
            {
                s_opening_zone_inside[side][i] = 0;
                continue;
            }

            int32_t dx = many_center_x - opening->activation_x;
            int32_t dy = many_center_y - opening->activation_y;

            uint8_t inside =
                dx >= -(int32_t)opening->activation_half_width &&
                dx <= (int32_t)opening->activation_half_width &&
                dy >= -(int32_t)opening->activation_half_height &&
                dy <= (int32_t)opening->activation_half_height;

            if (!inside)
            {
                s_opening_zone_inside[side][i] = 0;
                continue;
            }

            if (!s_opening_zone_inside[side][i] && out_message && opening->activation_message)
            {
                *out_message = opening->activation_message;
                if (out_opening_id)
                    *out_opening_id = opening->id;
            }

            s_opening_zone_inside[side][i] = 1;

            if (opening->required_progress_id != LEVEL_PROGRESS_ID_NONE &&
                !level_manager_progress_has(opening->required_progress_id))
            {
                continue;
            }

            if (level_manager_begin_opening_animation(side, i, opening, 1) != 0)
            {
                printf("Error: configuracion invalida de activacion de abertura\n");
                continue;
            }

            return 1;
        }
    }

    return 0;
}

void level_draw(uint8_t currentLevel, uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme) {
    
    switch (currentLevel)
    {
    case 1:
        level_01_builder(currentRoom, level, theme);
        break;
	case 2:
		level_02_builder(currentRoom, level, theme);
		break;
    case 3:
		level_03_builder(currentRoom, level, theme);
		break;
    case 4:
        level_04_builder(currentRoom, level, theme);
        break;
    case 7:
        level_07_builder(currentRoom, level, theme);
        break;
    default:
        break;
    }
}

static void spawn_whip_hit_effect(
    int32_t whip_x, int32_t whip_y, int32_t whip_w, int32_t whip_h,
    int32_t target_x, int32_t target_y, int32_t target_w, int32_t target_h,
    uint8_t vampire_killer)
{
    int32_t left = whip_x > target_x ? whip_x : target_x;
    int32_t top = whip_y > target_y ? whip_y : target_y;
    int32_t whip_right = whip_x + whip_w;
    int32_t target_right = target_x + target_w;
    int32_t whip_bottom = whip_y + whip_h;
    int32_t target_bottom = target_y + target_h;
    int32_t right = whip_right < target_right ? whip_right : target_right;
    int32_t bottom = whip_bottom < target_bottom ? whip_bottom : target_bottom;

    (void)misc_hit_effect_spawn(
        left + (right - left) / 2,
        top + (bottom - top) / 2,
        vampire_killer);
}

static void level_manager_reset_projectile(Enemy *enemy)
{
    enemy->projectile_active = 0;
    enemy->projectile_u = 0;
    enemy->projectile_v = 0;
    enemy->projectile_x_fp = 0;
    enemy->projectile_y_fp = 0;
    enemy->projectile_vx_fp = 0;
    enemy->projectile_vy_fp = 0;
}

void level_manager_render_entities(uint8_t currentLevel, uint8_t currentRoom, int32_t cam_x, int32_t cam_y, MANY_OBJECT *many_ptr)
{
    if (currentLevel < 1 || currentLevel > LEVELS_COUNT)
        return;

    const LEVEL_WORLD *level_info = LEVELS_INFO[currentLevel - 1];
    if (currentRoom < 1 || currentRoom > level_info->rooms)
        return;

    LEVEL_DATA *room_data = level_manager_get_current_room_data(currentLevel, currentRoom);
    if (!room_data)
        return;

    /* Si hay un evento en pantalla activo (pausa SotN), solo renderizamos sin actualizar físicas ni combate */
    if (event_banner_is_active())
    {
        for (int16_t i = 0; i < ARRAY_TWENTY; i++)
        {
            MiscObject *misc = &room_data->miscObjects[i];
            if (!misc->active)
                continue;

            if (misc->type < MISC_CANDLE)
            {
                relic_render_in_camera(misc, cam_x, cam_y, -1, -1, 0, 0);
            }
            else
            {
                misc_render_in_camera(misc, cam_x, cam_y, -1, -1, 0, 0);
            }
        }

        for (int16_t i = 0; i < MAX_ROOM_ENEMIES; i++)
        {
            Enemy *enemy = &room_data->enemies[i];
            if (enemy->type != ENEMY_NONE && enemy->active)
            {
                enemy_render(enemy, cam_x, cam_y);
            }
        }

        misc_hit_effects_render_in_camera(cam_x, cam_y);
        misc_death_flames_render_in_camera(cam_x, cam_y);
        misc_boss_reward_bursts_render_in_camera(cam_x, cam_y);
        return;
    }

    /* Usar el cuerpo completo para que también recoja objetos al saltar hacia ellos. */
    int32_t many_box_x = (int32_t)many_ptr->x;
    int32_t many_box_y = (int32_t)(many_ptr->y >> 8);
    int32_t many_box_w = MANY_COLLISION_WIDTH;
    int32_t many_box_h = MANY_COLLISION_HEIGHT;

    /* Obtener hitbox del látigo de Many en este frame si está atacando */
    int32_t whip_x = 0, whip_y = 0, whip_w = 0, whip_h = 0;
    uint8_t whip_active = many_get_whip_hitbox(&whip_x, &whip_y, &whip_w, &whip_h);
    uint8_t boss_death_active = level_manager_is_boss_death_active();

    /* Renderizar y evaluar colisiones de los misceláneos de la sala */
    for (int16_t i = 0; i < ARRAY_TWENTY; i++)
    {
        MiscObject *misc = &room_data->miscObjects[i];
        if (!misc->active)
            continue;

        if (misc->spawn_pending)
        {
            misc->x = (int32_t)many_ptr->x + (MANY_COLLISION_WIDTH / 2) - 8;
            int32_t spawn_y =
                (int32_t)(many_ptr->y >> 8) - (MANY_COLLISION_HEIGHT * 2);

            if (misc->boss_reward)
            {
                misc->boss_reward_target_y = spawn_y;
                misc->boss_reward_state = MISC_BOSS_REWARD_WAITING;
                misc->boss_reward_timer = 0;
                misc->falling = 0;
                misc->offset_y = 0;
            }
            else
            {
                misc->y = spawn_y;
                misc->falling = 1;
            }
            misc->spawn_pending = 0;
        }

        if (misc->boss_reward &&
            misc->boss_reward_state == MISC_BOSS_REWARD_WAITING &&
            !boss_death_active)
        {
            misc_boss_reward_start(misc, cam_y);
        }

        if (misc->boss_reward)
            misc_update(misc, &s_current_level);

        /* Si es reliquia (< MISC_CANDLE) */
        if (misc->type < MISC_CANDLE)
        {
            uint8_t relic_touched = relic_render_in_camera(
                misc, cam_x, cam_y,
                many_box_x, many_box_y, many_box_w, many_box_h);

            if (relic_touched)
            {
                if (misc->boss_reward)
                {
                    misc_boss_reward_burst_spawn(
                        misc->x + 8,
                        misc->y - misc->offset_y + 8);
                }
                many_collect_relic(many_ptr, misc->type);
                if (misc->progress_id != LEVEL_PROGRESS_ID_NONE)
                {
                    level_manager_progress_set(misc->progress_id);
                }
                GameEventFact fact = game_event_fact_item_collected(
                    s_current_room_level, s_current_room_index,
                    misc->id, (uint8_t)misc->type, 0);
                event_system_emit(&fact);
            }
        }
        else
        {
            if (!misc->boss_reward)
                misc_update(misc, &s_current_level);

            /* Cualquier otro misc (velas, dinero, etc.) */
            int16_t hit_many = misc_render_in_camera(
                misc, cam_x, cam_y,
                many_box_x, many_box_y, many_box_w, many_box_h);

            int32_t misc_world_y = misc->y - misc->offset_y;

            /* Comprobar si el látigo de Many golpea la vela/antorcha */
            if (misc->type == MISC_CANDLE && whip_active && check_collision_box_int(whip_x, whip_y, whip_w, whip_h, misc->x, misc_world_y, 16, 16))
            {
                spawn_whip_hit_effect(
                    whip_x, whip_y, whip_w, whip_h,
                    misc->x, misc_world_y, 16, 16,
                    many_ptr->reliq.has_vampire_killer);
                uint8_t money_value = 0;
                if (drop_tea())
                {
                    misc->type = MISC_TEA;
                    misc->horizontal_direction = 0;
                    misc->velocity_y = 0;
                    misc->falling = 1;
                    misc->value = MANY_TEA_STRESS_RELIEF;
                    misc->r = 128;
                    misc->g = 128;
                    misc->b = 128;
                    audio_play_sfx(AUDIO_SFX_BAG_DROP, SPEED_1X);
                }
                else
                {
                    money_value = (uint8_t)drop_money();
                }

                if (money_value)
                {
                    misc->type = MISC_CASH;
                    misc->horizontal_direction = 0;
                    misc->velocity_y = 0;
                    misc->falling = 1;
                    misc->value = money_value;
                    misc->r = money_value == 10 ? 111 : money_value == 50 ? 192 : 212;
                    misc->g = money_value == 10 ? 78 : money_value == 50 ? 192 : 175;
                    misc->b = money_value == 10 ? 55 : money_value == 50 ? 192 : 55;
                    audio_play_sfx(AUDIO_SFX_BAG_DROP, SPEED_1X);
                } else if (misc->type == MISC_CANDLE) {
                    misc->active = 0;
                }
            } else if (misc->type != MISC_CANDLE && hit_many)
            {
                misc->active = 0;
                if (misc->boss_reward)
                {
                    misc_boss_reward_burst_spawn(
                        misc->x + 8,
                        misc->y - misc->offset_y + 8);
                }
                many_collect_misc(many_ptr, misc->type, misc->value);
                if (misc->progress_id != LEVEL_PROGRESS_ID_NONE)
                {
                    level_manager_progress_set(misc->progress_id);
                }
                GameEventFact fact = game_event_fact_item_collected(
                    s_current_room_level, s_current_room_index,
                    misc->id, (uint8_t)misc->type, misc->value);
                event_system_emit(&fact);
            }
        }
    }

    /* 2. Actualizar, evaluar combate y renderizar los enemigos de la sala */
    int32_t many_full_y = (int32_t)(many_ptr->y >> 8);
    int32_t many_hurt_x = 0, many_hurt_y = 0, many_hurt_w = 0, many_hurt_h = 0;
    uint8_t many_can_take_damage = many_get_hurtbox(many_ptr, &many_hurt_x, &many_hurt_y, &many_hurt_w, &many_hurt_h);

    for (int16_t i = 0; i < MAX_ROOM_ENEMIES; i++)
    {
        Enemy *enemy = &room_data->enemies[i];
        if (enemy->type == ENEMY_NONE)
            continue;

        if (!whip_active)
        {
            enemy->hit_this_attack = 0;
        }

        /* Actualizar lógica e IA del enemigo (incluso si está inactivo esperando respawn) */
        enemy_update(enemy, (int32_t)many_ptr->x, many_full_y, (int32_t)s_current_level.pixel_width, (int32_t)s_current_level.pixel_height);

        if (enemy->type == ENEMY_OZIEL &&
            enemy->state != OZIEL_STATE_INSTALL_KILL)
        {
            many_set_controls_locked(0);
        }

        /* Comprobar colisión del arma acoplada contra Many */
        int32_t attached_weapon_x = 0;
        int32_t attached_weapon_y = 0;
        int32_t attached_weapon_w = 0;
        int32_t attached_weapon_h = 0;

        uint8_t attached_weapon_active = 0;
        if (!enemy->is_dying)
        {
            if (enemy->type == ENEMY_IORI)
            {
                attached_weapon_active = iori_get_attack_hitbox(
                    enemy,
                    &attached_weapon_x,
                    &attached_weapon_y,
                    &attached_weapon_w,
                    &attached_weapon_h);
            }
            else if (enemy->type == ENEMY_OZIEL)
            {
                attached_weapon_active = oziel_get_attack_hitbox(
                    enemy,
                    &attached_weapon_x,
                    &attached_weapon_y,
                    &attached_weapon_w,
                    &attached_weapon_h);
            }
            else
            {
                attached_weapon_active =
                    ground_enemy_get_attached_weapon_hitbox(
                        enemy,
                        &attached_weapon_x,
                        &attached_weapon_y,
                        &attached_weapon_w,
                        &attached_weapon_h);
            }
        }

        if (attached_weapon_active && many_can_take_damage && check_collision_box_int(
                many_hurt_x,
                many_hurt_y,
                many_hurt_w,
                many_hurt_h,
                attached_weapon_x,
                attached_weapon_y,
                attached_weapon_w,
                attached_weapon_h))
        {
            many_take_damage(
                many_ptr,
                enemy->damage,
                attached_weapon_x);

            many_can_take_damage = 0;
        }

        /* Comprobar colision de arma arrojadiza contra many */
        if (!enemy->is_dying &&
            (enemy->weaponType == WEAPON_TYPE_PROJECTILE || enemy->type == ENEMY_IORI) &&
            enemy->projectile_active)
        {
            int32_t projectile_x =
                enemy->projectile_x_fp >> GROUND_ENEMY_FP_SHIFT;
            int32_t projectile_y =
                enemy->projectile_y_fp >> GROUND_ENEMY_FP_SHIFT;
            int32_t projectile_screen_x = projectile_x - cam_x;
            int32_t projectile_screen_y = projectile_y - cam_y;
            int32_t projectile_w = enemy->weapon_offset;
            int32_t projectile_h = enemy->weapon_offset;

            if (enemy->type == ENEMY_SKELETON)
            {
                projectile_w = GROUND_ENEMY_WEAPON_W;
                projectile_h = GROUND_ENEMY_WEAPON_H;
            }
            else if (enemy->type == ENEMY_IORI)
            {
                projectile_w = 24;
                projectile_h = 16;
            }

            uint8_t touches_many =
                many_ptr->hp > 0 &&
                check_collision_box_int(
                    (int32_t)many_ptr->x, many_full_y,
                    MANY_COLLISION_WIDTH, MANY_COLLISION_HEIGHT,
                    projectile_x, projectile_y,
                    projectile_w, projectile_h);

            uint8_t outside_screen =
                projectile_screen_x + projectile_w <= 0 ||
                projectile_screen_x >= SCREEN_XRES ||
                projectile_screen_y + projectile_h <= 0 ||
                projectile_screen_y >= SCREEN_YRES;

            uint8_t hits_hurtbox = many_can_take_damage &&
                check_collision_box_int(
                    many_hurt_x, many_hurt_y, many_hurt_w, many_hurt_h,
                    projectile_x, projectile_y,
                    projectile_w, projectile_h);

            if (hits_hurtbox)
            {
                many_take_damage(many_ptr, enemy->damage, projectile_x);
                many_can_take_damage = 0;
                level_manager_reset_projectile(enemy);
            }
            else if (!many_can_take_damage && touches_many)
            {
                /* Evita que el proyectil atraviese a Many durante sus i-frames. */
                level_manager_reset_projectile(enemy);
            }
            else if (outside_screen)
            {
                level_manager_reset_projectile(enemy);
            }
        }

        if (!enemy->active)
            continue;

        int32_t enemy_hit_x = enemy->x;
        int32_t enemy_hit_y = enemy->y;
        int32_t enemy_hit_w = enemy->col_w;
        int32_t enemy_hit_h = enemy->col_h;
        if (enemy->type == ENEMY_FLYING_DEMON)
        {
            flying_demon_get_hitbox(
                enemy,
                &enemy_hit_x,
                &enemy_hit_y,
                &enemy_hit_w,
                &enemy_hit_h);
        }

        /* Comprobar si el látigo de Many golpea al enemigo */
        if (!enemy->is_dying &&
            whip_active &&
            !enemy->hit_this_attack &&
            check_collision_box_int(whip_x, whip_y, whip_w, whip_h,
                                    enemy_hit_x, enemy_hit_y, enemy_hit_w, enemy_hit_h))
        {
            uint8_t can_damage =
                enemy->invulnerable_timer == 0 &&
                (enemy->type != ENEMY_ZOMBIE ||
                 enemy->state == ZOMBIE_STATE_WALKING) &&
                (enemy->type != ENEMY_MERMAN ||
                 merman_is_contact_active(enemy));

            if (can_damage)
            {
                enemy->hit_this_attack = 1;

                uint8_t killed = enemy_take_damage(enemy, many_ptr->att + (many_ptr->reliq.has_vampire_killer ? 5 : 0));

                if (enemy->type == ENEMY_OZIEL)
                    many_set_controls_locked(1);

                spawn_whip_hit_effect(whip_x, whip_y, whip_w, whip_h,
                                    enemy_hit_x, enemy_hit_y, enemy_hit_w, enemy_hit_h,
                                    many_ptr->reliq.has_vampire_killer);

                if (killed)
                {
                    many_add_exp(many_ptr, enemy->exp, enemy->level);
                    GameEventFact fact = game_event_fact_enemy_defeated(
                        s_current_room_level, s_current_room_index,
                        enemy->id, (uint8_t)enemy->type);
                    event_system_emit(&fact);

                    if (enemy->progress_id != LEVEL_PROGRESS_ID_NONE &&
                        enemy->type != ENEMY_MERMAN)
                    {
                        level_manager_progress_set(enemy->progress_id);
                    }
                }
            }
        }

        /* Comprobar colisión del enemigo contra el hurtbox de Many para infligir daño */
        /* Nota: el zombie solo hace daño cuando ya ha emergido y está caminando */
        uint8_t deals_contact_damage;
        if (enemy->type == ENEMY_IORI || enemy->damage == 0) {
            deals_contact_damage = 0;
        }
        else if (ground_enemy_supports_type(enemy->type))
        {
            deals_contact_damage = 1;
        }
        else if (enemy->type == ENEMY_MERMAN)
        {
            deals_contact_damage =
                merman_is_contact_active(enemy);
        }
        else
        {
            deals_contact_damage = enemy->type != ENEMY_ZOMBIE || enemy->state == ZOMBIE_STATE_WALKING;
        }

        if (!enemy->is_dying && enemy->active && deals_contact_damage && many_can_take_damage &&
            check_collision_box_int(many_hurt_x, many_hurt_y, many_hurt_w, many_hurt_h,
                                    enemy_hit_x, enemy_hit_y, enemy_hit_w, enemy_hit_h))
        {
            many_take_damage(many_ptr, enemy->damage, enemy_hit_x);
            /* Al entrar en estado HURT, queda invulnerable para evitar multihits en este mismo frame */
            many_can_take_damage = 0;
        }

        /* Renderizar enemigo en pantalla */
        enemy_render(enemy, cam_x, cam_y);
    }
    misc_hit_effects_render_in_camera(cam_x, cam_y);
    misc_death_flames_render_in_camera(cam_x, cam_y);
    misc_boss_reward_bursts_render_in_camera(cam_x, cam_y);
}

uint8_t level_manager_is_boss_death_active(void)
{
    LEVEL_DATA *room_data = level_manager_get_current_room_data(s_current_room_level, s_current_room_index);
    if (!room_data)
        return 0;

    for (int16_t i = 0; i < MAX_ROOM_ENEMIES; i++)
    {
        Enemy *enemy = &room_data->enemies[i];
        if (enemy->type != ENEMY_NONE && enemy->active && enemy->is_dying && enemy->category == ENEMY_CATEGORY_BOSS)
        {
            return 1;
        }
    }

    return 0;
}

void level_manager_apply_entity_visibility(uint8_t level, uint8_t room, uint16_t entity_id, uint8_t visible)
{
    if (entity_id == 0)
        return;

    if (level == s_current_room_level && room == s_current_room_index)
    {
        for (uint8_t i = 0; i < MAX_ROOM_ENEMIES; i++)
        {
            Enemy *enemy = &s_current_room_data.enemies[i];
            if (enemy->id == entity_id)
            {
                enemy->active = visible;
                break;
            }
        }
    }
}

void level_manager_apply_object_state(uint8_t level, uint8_t room, uint16_t object_id, uint8_t active)
{
    if (object_id == 0)
        return;

    if (level == s_current_room_level && room == s_current_room_index)
    {
        for (uint8_t i = 0; i < ARRAY_TWENTY; i++)
        {
            MiscObject *misc = &s_current_room_data.miscObjects[i];
            if (misc->id == object_id)
            {
                /* Si ya se recolecto, mantener inactivo permanentemente */
                if (misc->progress_id != LEVEL_PROGRESS_ID_NONE &&
                    level_manager_progress_has(misc->progress_id))
                {
                    misc->active = 0;
                    return;
                }
                if (active &&
                    (!misc->active ||
                     (misc->boss_reward &&
                      misc->boss_reward_state == MISC_BOSS_REWARD_NONE)))
                {
                    uint8_t spawn_at_player =
                        misc->boss_reward || (misc->x == 0 && misc->y == 0);

                    misc->velocity_y = 0;
                    misc->falling = spawn_at_player && !misc->boss_reward;
                    misc->spawn_pending = spawn_at_player;
                    misc->boss_reward_state = misc->boss_reward
                        ? MISC_BOSS_REWARD_WAITING
                        : MISC_BOSS_REWARD_NONE;
                    misc->boss_reward_timer = 0;
                    misc->offset_y = 0;
                }
                else if (!active)
                {
                    misc->velocity_y = 0;
                    misc->falling = 0;
                    misc->spawn_pending = 0;
                    misc->boss_reward_state = MISC_BOSS_REWARD_NONE;
                    misc->boss_reward_timer = 0;
                }
                misc->active = active;
                break;
            }
        }
    }
}

void level_manager_apply_room_event_actions(uint8_t currentLevel, uint8_t currentRoom)
{
    uint8_t rule_count = event_system_get_rule_count();
    for (uint8_t r = 0; r < rule_count; r++)
    {
        const GameEventRule *rule = event_system_get_rule_by_index(r);
        if (!rule)
            continue;

        uint8_t is_completed = event_system_is_rule_completed(rule->id);
        if (!is_completed && rule->persistence_flag != 0)
        {
            is_completed = level_manager_progress_has(rule->persistence_flag);
        }

        if (is_completed)
        {
            for (uint8_t a = 0; a < rule->action_count; a++)
            {
                const GameEventAction *action = &rule->actions[a];
                if (action->type == EVENT_ACTION_SET_ENTITY_VISIBILITY)
                {
                    if (action->data.entity_visibility.level == currentLevel &&
                        action->data.entity_visibility.room == currentRoom)
                    {
                        level_manager_apply_entity_visibility(
                            currentLevel, currentRoom,
                            action->data.entity_visibility.entity_id,
                            action->data.entity_visibility.visible);
                    }
                }
                else if (action->type == EVENT_ACTION_ENABLE_OBJECT)
                {
                    if (action->data.object_state.level == currentLevel &&
                        action->data.object_state.room == currentRoom)
                    {
                        level_manager_apply_object_state(
                            currentLevel, currentRoom,
                            action->data.object_state.object_id,
                            action->data.object_state.active);
                    }
                }
            }
        }
    }
}

int level_manager_load_room(uint8_t currentLevel, uint8_t currentRoom)
{
    if (currentLevel < 1 || currentLevel > LEVELS_COUNT)
        return -1;

    misc_hit_effects_clear();
    misc_death_flames_clear();
    misc_boss_reward_bursts_clear();

    const LEVEL_WORLD *level_info = LEVELS_INFO[currentLevel - 1];
    if (currentRoom < 1 || currentRoom > level_info->rooms)
        return -1;

    memcpy(&s_current_room_data, &level_info->level_data[currentRoom - 1],sizeof(s_current_room_data));
    memset(&s_opening_animation, 0, sizeof(s_opening_animation));
    memset(s_opening_zone_inside, 0, sizeof(s_opening_zone_inside));
    memset(s_opening_requests, 0, sizeof(s_opening_requests));
    s_opening_request_count = 0;

    if (level_manager_apply_opening_progress(&s_current_room_data.skip_border) != 0)
    {
        printf("Error: configuracion de aberturas invalida en nivel %u, habitacion %u\n",
               currentLevel, currentRoom);
        return -1;
    }

    for (LevelBorderSide side = LEVEL_BORDER_SIDE_FLOOR; side <= LEVEL_BORDER_SIDE_WALL_RIGHT; side++)
    {
        uint8_t opening_count = 0;
        BorderOpening *openings = level_manager_get_openings(
            &s_current_room_data.skip_border,
            side,
            &opening_count);

        if (!openings || opening_count > LEVEL_MAX_OPENINGS)
        {
            printf("Error: configuracion de aberturas invalida en nivel %u, habitacion %u, borde %u\n",
                   (unsigned)currentLevel,
                   (unsigned)currentRoom,
                   (unsigned)side);
            return -1;
        }

        for (uint8_t i = 0; i < opening_count; i++)
        {
            const BorderOpening *opening = &openings[i];

            if (opening->activation_enabled &&
                opening->required_progress_id > LEVEL_PROGRESS_MAX_ID)
            {
                printf("Error: required_progress_id invalido en nivel %u, habitacion %u, borde %u, abertura %u\n",
                       (unsigned)currentLevel,
                       (unsigned)currentRoom,
                       (unsigned)side,
                       (unsigned)i);
                return -1;
            }
        }
    }

    for (uint8_t i = 0; i < ARRAY_TWENTY; i++)
    {
        const MiscObject *misc = &s_current_room_data.miscObjects[i];
        if (misc->progress_id > LEVEL_PROGRESS_MAX_ID ||
            (misc->type > 0 && misc->type < MISC_CANDLE &&
             misc->progress_id == LEVEL_PROGRESS_ID_NONE))
        {
            printf("Error: configuracion de progreso invalida en nivel %u, habitacion %u, objeto %u\n",
                   currentLevel, currentRoom, i);
            return -1;
        }
    }
    for (uint8_t i = 0; i < MAX_ROOM_ENEMIES; i++)
    {
        if (s_current_room_data.enemies[i].progress_id > LEVEL_PROGRESS_MAX_ID)
        {
            printf("Error: progress id invalido en nivel %u, habitacion %u, enemigo %u\n",
                   currentLevel, currentRoom, i);
            return -1;
        }
    }

    s_current_room_level = currentLevel;
    s_current_room_index = currentRoom;
    LEVEL_DATA *room_data = &s_current_room_data;

    for (uint8_t i = 0; i < ARRAY_TWENTY; i++)
    {
        MiscObject *misc = &room_data->miscObjects[i];
        uint8_t base_active = level_info->level_data[currentRoom - 1].miscObjects[i].active;

        if (misc->initial_state_saved || (misc->type >= MISC_CANDLE && base_active))
        {
            if (!misc->initial_state_saved)
            {
                misc->initial_type = misc->type;
                misc->initial_y = misc->y;
                misc->initial_state_saved = 1;
                misc->initial_r = 128;
                misc->initial_g = 128;
                misc->initial_b = 128;
            }

            misc->type = misc->initial_type;
            misc->y = misc->initial_y;
            misc->active = base_active;
            misc->velocity_y = 0;
            misc->falling = 0;
            misc->spawn_pending = 0;
            misc->boss_reward_state = MISC_BOSS_REWARD_NONE;
            misc->boss_reward_timer = 0;
            misc->boss_reward_target_y = 0;
            misc->current_frame = 0;
            misc->offset_y = 0;
            misc->horizontal_direction = 0;
            misc->r = misc->initial_r;
            misc->g = misc->initial_g;
            misc->b = misc->initial_b;
        }

        /* Las reliquias mantienen su estado; los demás misc reaparecen al entrar si estaban activos inicialmente */
        if (misc->type >= MISC_CANDLE)
        {
            misc->active = base_active;
            misc->spawn_pending = 0;
            misc->boss_reward_state = MISC_BOSS_REWARD_NONE;
            misc->boss_reward_timer = 0;
            misc->boss_reward_target_y = 0;
            if (misc->type == MISC_CASH)
            {
                misc->type = MISC_CANDLE;
                // TODO Restablecer a la posicion original de la vela
                // misc->y -= 16;
            }
        }

        if (level_manager_progress_has(misc->progress_id))
            misc->active = 0;

        if (misc->active && misc->boss_reward &&
            misc->boss_reward_state == MISC_BOSS_REWARD_NONE)
        {
            misc->spawn_pending = 1;
            misc->boss_reward_state = MISC_BOSS_REWARD_WAITING;
        }
    }

    /* Restablecer enemigos de la habitación a sus posiciones iniciales */
    for (uint8_t i = 0; i < MAX_ROOM_ENEMIES; i++)
    {
        Enemy *enemy = &room_data->enemies[i];
        if (enemy->type != ENEMY_NONE)
        {
            if (level_manager_progress_has(enemy->progress_id))
            {
                enemy->type = ENEMY_NONE;
                enemy->active = 0;
                continue;
            }

            if (enemy->initial_x == 0 && enemy->initial_y == 0 && (enemy->x != 0 || enemy->y != 0))
            {
                enemy->initial_x = enemy->x;
                enemy->initial_y = enemy->y;
            }
            uint8_t configured_active = enemy->active;
            enemy_reset(enemy);
            enemy->active = configured_active;
        }
    }

    /* Aplicar acciones de eventos reconstruidas para la sala actual */
    level_manager_apply_room_event_actions(currentLevel, currentRoom);

    char buffer[32];

    /* 1. Cargar texturas del nivel (tileset y fondos) desde CD solo si cambió el nivel */
    if (s_cached_level != currentLevel)
    {
        /* Cargar tileset si difiere del actual en VRAM */
        if (strcmp(s_cached_tilename, level_info->tilename) != 0)
        {
            sprintf(buffer, "\\ASSETS\\IMG\\TEXTURES\\TILESETS\\%s.TIM", level_info->tilename);
            int res = cd_load_image(buffer, &s_tileset_tim);
            if (res != 0)
            {
                printf("Error al cargar tileset %s (codigo %d)\n", buffer, res);
                return res;
            }
            strncpy(s_cached_tilename, level_info->tilename, sizeof(s_cached_tilename) - 1);
            s_cached_tilename[sizeof(s_cached_tilename) - 1] = '\0';
        }

        /* Cargar fondos del nivel */
        s_background_count = 0;
        for (int i = 0; i < BACKGROUND_MAX; i++)
        {
            if (level_info->bgname[i][0] == '\0')
                continue;

            sprintf(buffer, "\\ASSETS\\IMG\\TEXTURES\\BCKG\\%s.TIM", level_info->bgname[i]);
            int result = cd_load_image(buffer, &s_background_tim[s_background_count]);
            if (result != 0)
            {
                printf("Error al cargar fondo %s (codigo %d)\n", buffer, result);
                return result;
            }
            s_background_count++;
        }

        s_cached_level = currentLevel;
    }

    /* 2. Generar base del nivel dinámico */
    level_generate_base(
        &s_current_level,
        room_data->width_tiles,
        room_data->height_tiles,
        room_data->level_orientation,
        &s_tileset_tim,
        &s_default_theme,
        room_data->skip_border);
    level_manager_apply_background_color(level_info, room_data);

    /* 3. Dibujar la geometría y plataformas específicas del nivel */
    level_draw(currentLevel, currentRoom, &s_current_level, &s_default_theme);

    /* 4. Asignar los fondos precargados en VRAM sin leer nuevamente el CD */
    CD_TEXTURE selected_backgrounds[BACKGROUND_MAX] = {0};
    uint8_t selected_count = room_data->background_count;

    if (selected_count == 0)
    {
        /* Compatibilidad: si no se configura la habitación, usar todos los fondos. */
        level_set_background(
            &s_current_level,
            s_background_tim,
            s_background_count,
            room_data->background_layout);
    }
    else
    {
        if (selected_count > BACKGROUND_MAX || selected_count > s_background_count)
        {
            printf("Error: configuracion de fondos invalida en nivel %u, habitacion %u\n",
                currentLevel, currentRoom);
            return -1;
        }

        for (uint8_t i = 0; i < selected_count; i++)
        {
            uint8_t bg_index = room_data->background_indices[i];

            if (bg_index >= s_background_count)
            {
                printf("Error: indice de fondo invalido (%u) en nivel %u, habitacion %u\n",
                    bg_index, currentLevel, currentRoom);
                return -1;
            }

            selected_backgrounds[i] = s_background_tim[bg_index];
        }

        level_set_background(
            &s_current_level,
            selected_backgrounds,
            selected_count,
            room_data->background_layout);
    }

    /* 5. Configurar puertas de entrada y salida de los extremos del nivel */
    if (level_info->enter_door.active && currentRoom == 1)
    {
        level_set_enter_door(&s_current_level, &level_info->enter_door);
    }
    if (level_info->exit_door.active && currentRoom == level_info->rooms)
    {
        level_set_exit_door(&s_current_level, &level_info->exit_door);
    }

    return 0;
}

void level_manager_invalidate_texture_cache(void)
{
    s_cached_level = 0;
    s_cached_tilename[0] = '\0';
    s_background_count = 0;
}

void level_manager_spawn_player(uint8_t currentLevel, uint8_t currentRoom,
                                uint8_t spawn_at_exit,
                                int32_t custom_spawn_x, int32_t custom_spawn_y)
{
    (void)currentLevel;
    (void)currentRoom;

    MANY_OBJECT *many_ptr = many_get_instance();
    const int32_t spawn_margin = 2 * TILE_SIZE;
    int32_t default_spawn_y = (int32_t)s_current_level.pixel_height - (3 * TILE_SIZE) - MANY_COLLISION_HEIGHT;

    int32_t left_spawn_x = spawn_margin;
    int32_t right_spawn_x = (int32_t)s_current_level.pixel_width - MANY_COLLISION_WIDTH - spawn_margin;
    LevelDoor *exit_door = level_get_exit_door(&s_current_level);
    LevelDoor *enter_door = level_get_enter_door(&s_current_level);
    LevelDoor *destination_door = spawn_at_exit ? exit_door : enter_door;
    uint8_t spawn_direction = (destination_door && destination_door->active) ? !destination_door->rotateu : (spawn_at_exit ? 0 : 1);
    int32_t spawn_x;
    int32_t spawn_y;

    if (custom_spawn_x >= 0 || custom_spawn_y >= 0)
    {
        spawn_x = (custom_spawn_x >= 0) ? custom_spawn_x : (spawn_at_exit ? right_spawn_x : left_spawn_x);
        spawn_y = (custom_spawn_y >= 0) ? custom_spawn_y : default_spawn_y;
    }
    else if (spawn_at_exit)
    {
        spawn_x = (exit_door && exit_door->active) ? (exit_door->x - MANY_COLLISION_WIDTH - 8) : right_spawn_x;
        spawn_y = default_spawn_y;
    }
    else
    {
        spawn_x = (enter_door && enter_door->active) ? (enter_door->x + DOOR_W_BASE + 8) : left_spawn_x;
        spawn_y = default_spawn_y;
    }

    many_set_position(spawn_x, spawn_y);
    many_ptr->direction = spawn_direction;
}

LevelTransitionResult level_manager_check_transitions(uint8_t currentLevel, uint8_t currentRoom)
{
    LevelTransitionResult result;
    memset(&result, 0, sizeof(result));
    result.custom_spawn_x = -1;
    result.custom_spawn_y = -1;
    result.transition_door_idx = -1;
    result.target_level = currentLevel;
    result.target_room = currentRoom;

    if (currentLevel < 1 || currentLevel > LEVELS_COUNT)
        return result;

    const LEVEL_WORLD *level_info = LEVELS_INFO[currentLevel - 1];
    if (currentRoom < 1 || currentRoom > level_info->rooms)
        return result;

    LEVEL_DATA *room_data = level_manager_get_current_room_data(currentLevel, currentRoom);
    if (!room_data)
        return result;

    MANY_OBJECT *many_ptr = many_get_instance();

    /* Bounding box completo de Many (enteros sin floats) */
    int32_t many_box_x = many_ptr->x;
    int32_t many_box_y = many_ptr->y >> 8;
    int32_t many_box_w = MANY_COLLISION_WIDTH;
    int32_t many_box_h = MANY_COLLISION_HEIGHT;

    /* 1. Comprobar colisión con puertas activas */
    for (uint8_t d = 0; d < s_current_level.door_count; d++)
    {
        LevelDoor *door = &s_current_level.doors[d];
        if (!door->active)
            continue;

        if (door->type == DOOR_TYPE_ENTER &&
            currentRoom == 1 &&
            (door->target_level > 0 || currentLevel > 1))
        {
            if (check_collision_box_int(many_box_x, many_box_y, many_box_w, many_box_h, door->x, door->y, DOOR_W_BASE, DOOR_H))
            {
                int16_t target_level = (door->target_level > 0)
                                           ? door->target_level
                                           : (int16_t)(currentLevel - 1);
                if (target_level < 1 || target_level > LEVELS_COUNT)
                    return result;

                int16_t target_room = (door->target_room > 0)
                                          ? door->target_room
                                          : (int16_t)LEVELS_INFO[target_level - 1]->rooms;
                if (target_room < 1 ||
                    target_room > LEVELS_INFO[target_level - 1]->rooms)
                    return result;

                door->open = 1;
                result.triggered = 1;
                result.door_transition = TRANSITION_ENTER_DOOR;
                result.transition_door_idx = (int8_t)d;
                result.target_level = (uint8_t)target_level;
                result.target_room = (uint8_t)target_room;
                result.spawn_at_exit = 1;
                result.custom_spawn_x = (door->target_x >= 0) ? door->target_x : -1;
                result.custom_spawn_y = (door->target_y >= 0) ? door->target_y : -1;
                return result;
            }
        }
        else if (door->type == DOOR_TYPE_EXIT &&
                 currentRoom == level_info->rooms &&
                 (door->target_level > 0 || currentLevel < LEVELS_COUNT))
        {
            if (check_collision_box_int(many_box_x, many_box_y, many_box_w, many_box_h,
                                        door->x, door->y, DOOR_W_BASE, DOOR_H))
            {
                int16_t target_level = (door->target_level > 0)
                                           ? door->target_level
                                           : (int16_t)(currentLevel + 1);
                if (target_level < 1 || target_level > LEVELS_COUNT)
                    return result;

                int16_t target_room = (door->target_room > 0)
                                          ? door->target_room
                                          : 1;
                if (target_room < 1 ||
                    target_room > LEVELS_INFO[target_level - 1]->rooms)
                    return result;

                door->open = 1;
                result.triggered = 1;
                result.door_transition = TRANSITION_EXIT_DOOR;
                result.transition_door_idx = (int8_t)d;
                result.target_level = (uint8_t)target_level;
                result.target_room = (uint8_t)target_room;
                result.spawn_at_exit = 0;
                result.custom_spawn_x = (door->target_x >= 0) ? door->target_x : -1;
                result.custom_spawn_y = (door->target_y >= 0) ? door->target_y : -1;
                return result;
            }
        }
    }

    /* 2. Comprobar bordes de cuarto y aberturas/huecos configurados */
    LevelDoor *active_enter_door = level_get_enter_door(&s_current_level);
    LevelDoor *active_exit_door = level_get_exit_door(&s_current_level);
    const LevelSkipBorder *current_border = &room_data->skip_border;

    /* Borde Izquierdo */
    if (many_ptr->x <= 0)
    {
        int32_t many_mid_y = (many_ptr->y >> 8) + (MANY_COLLISION_HEIGHT / 2);
        uint16_t many_ty = (uint16_t)(many_mid_y >> 4);
        const BorderOpening *opening = level_border_find_opening_at(
            current_border->wall_left_openings,
            current_border->wall_left_openings_count,
            many_ty);

        if (opening && opening->target_room > 0)
        {
            result.triggered = 1;
            result.target_room = opening->target_room;
            if (opening->target_level > 0)
                result.target_level = opening->target_level;
            result.spawn_at_exit = 1;
            result.custom_spawn_x = (opening->target_x >= 0) ? opening->target_x : -1;
            result.custom_spawn_y = (opening->target_y >= 0) ? opening->target_y : -1;
            return result;
        }
        else if (!opening && !level_manager_border_side_skipped(
                     current_border, LEVEL_BORDER_SIDE_WALL_LEFT) &&
                 level_border_has_opening_at(
                     current_border->wall_left_openings,
                     current_border->wall_left_openings_count,
                     many_ty))
        {
            return result;
        }
        else if (currentRoom > 1)
        {
            result.triggered = 1;
            result.target_room = currentRoom - 1;
            result.spawn_at_exit = 1;
            return result;
        }
        else if (currentLevel > 1 && (!active_enter_door || !active_enter_door->active))
        {
            result.triggered = 1;
            result.target_level = currentLevel - 1;
            result.target_room = LEVELS_INFO[currentLevel - 2]->rooms;
            result.spawn_at_exit = 1;
            return result;
        }
    }

    /* Borde Derecho */
    int32_t room_max_x = (int32_t)s_current_level.pixel_width - MANY_COLLISION_WIDTH;
    if ((int32_t)many_ptr->x >= room_max_x)
    {
        int32_t many_mid_y = (many_ptr->y >> 8) + (MANY_COLLISION_HEIGHT / 2);
        uint16_t many_ty = (uint16_t)(many_mid_y >> 4);
        const BorderOpening *opening = level_border_find_opening_at(
            current_border->wall_right_openings,
            current_border->wall_right_openings_count,
            many_ty);

        if (opening && opening->target_room > 0)
        {
            result.triggered = 1;
            result.target_room = opening->target_room;
            if (opening->target_level > 0)
                result.target_level = opening->target_level;
            result.spawn_at_exit = 0;
            result.custom_spawn_x = (opening->target_x >= 0) ? opening->target_x : -1;
            result.custom_spawn_y = (opening->target_y >= 0) ? opening->target_y : -1;
            return result;
        }
        else if (!opening && !level_manager_border_side_skipped(
                     current_border, LEVEL_BORDER_SIDE_WALL_RIGHT) &&
                 level_border_has_opening_at(
                     current_border->wall_right_openings,
                     current_border->wall_right_openings_count,
                     many_ty))
        {
            return result;
        }
        else if (currentRoom < level_info->rooms)
        {
            result.triggered = 1;
            result.target_room = currentRoom + 1;
            result.spawn_at_exit = 0;
            return result;
        }
        else if (currentLevel < LEVELS_COUNT && (!active_exit_door || !active_exit_door->active))
        {
            result.triggered = 1;
            result.target_level = currentLevel + 1;
            result.target_room = 1;
            result.spawn_at_exit = 0;
            return result;
        }
    }

    /* Borde Superior (Techo) */
    if ((many_ptr->y >> 8) <= 0)
    {
        int32_t many_mid_x = (int32_t)many_ptr->x + (MANY_COLLISION_WIDTH / 2);
        uint16_t many_tx = (uint16_t)(many_mid_x >> 4);
        const BorderOpening *opening = level_border_find_opening_at(
            current_border->ceiling_openings,
            current_border->ceiling_openings_count,
            many_tx);

        if (opening && opening->target_room > 0)
        {
            result.triggered = 1;
            result.target_room = opening->target_room;
            if (opening->target_level > 0)
                result.target_level = opening->target_level;
            result.custom_spawn_x = (opening->target_x >= 0) ? opening->target_x : many_ptr->x;
            result.custom_spawn_y = (opening->target_y >= 0) ? opening->target_y : -1;
            return result;
        }
    }

    /* Borde Inferior (Piso) */
    int32_t room_max_y = (int32_t)s_current_level.pixel_height - MANY_COLLISION_HEIGHT;
    if ((many_ptr->y >> 8) >= room_max_y)
    {
        int32_t many_mid_x = (int32_t)many_ptr->x + (MANY_COLLISION_WIDTH / 2);
        uint16_t many_tx = (uint16_t)(many_mid_x >> 4);
        const BorderOpening *opening = level_border_find_opening_at(
            current_border->floor_openings,
            current_border->floor_openings_count,
            many_tx);

        if (opening && opening->target_room > 0)
        {
            result.triggered = 1;
            result.target_room = opening->target_room;
            if (opening->target_level > 0)
                result.target_level = opening->target_level;
            result.custom_spawn_x = (opening->target_x >= 0) ? opening->target_x : many_ptr->x;
            result.custom_spawn_y = (opening->target_y >= 0) ? opening->target_y : 1;
            return result;
        }
    }

    return result;
}

void level_manager_play_door_transition(const LevelTransitionResult *transition_info)
{
    if (!transition_info || transition_info->door_transition == TRANSITION_NONE)
        return;

    LevelDoor *door = (transition_info->transition_door_idx >= 0)
                          ? level_get_door(&s_current_level, (uint8_t)transition_info->transition_door_idx)
                          : ((transition_info->door_transition == TRANSITION_EXIT_DOOR)
                                 ? level_get_exit_door(&s_current_level)
                                 : level_get_enter_door(&s_current_level));

    /* 1. Esperar a que la puerta termine de abrirse */
    while (door && door->current_frame < DOOR_SPRITES - 1)
    {
        MANY_OBJECT *many_ptr = many_get_instance();
        level_update_camera(&s_current_level, many_ptr->x, (many_ptr->y >> 8), MANY_COLLISION_WIDTH, MANY_COLLISION_HEIGHT);

        int32_t cam_x, cam_y;
        level_get_camera_pos(&s_current_level, &cam_x, &cam_y);

        level_render(&s_current_level);
        many_render_in_camera(cam_x, cam_y);
        graphic_display();
    }

    /* 2. Many cruza en sentido contrario al de apertura de la puerta */
    int8_t walk_direction = door
                                ? (door->rotateu ? 1 : -1)
                                : ((transition_info->door_transition == TRANSITION_EXIT_DOOR) ? 1 : -1);
    int32_t target_x = door
                           ? (door->x + (walk_direction * 32))
                           : ((walk_direction > 0) ? (int32_t)s_current_level.pixel_width : 0);
    MANY_OBJECT *many_ptr = many_get_instance();

    while ((walk_direction > 0 && (int32_t)many_ptr->x < target_x) ||
           (walk_direction < 0 && (int32_t)many_ptr->x > target_x))
    {
        many_auto_walk_step(walk_direction);

        level_update_camera(&s_current_level, many_ptr->x, (many_ptr->y >> 8), MANY_COLLISION_WIDTH, MANY_COLLISION_HEIGHT);

        int32_t cam_x, cam_y;
        level_get_camera_pos(&s_current_level, &cam_x, &cam_y);

        level_render(&s_current_level);
        many_render_in_camera(cam_x, cam_y);
        graphic_display();
    }
}
