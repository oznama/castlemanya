#pragma once

#include <stdint.h>

#include "level_generator.h"
#include "level_progress.h"
#include "../../gameplay/many.h"
#include "../../gameplay/misc.h"
#include "../../gameplay/enemy.h"
#include "../../graphics/door.h"
#include "../utils.h"

#define ARRAY_TWENTY 20
#define MAX_ROOM_ENEMIES 12

typedef enum
{
    LEVEL_BORDER_SIDE_FLOOR,
    LEVEL_BORDER_SIDE_CEILING,
    LEVEL_BORDER_SIDE_WALL_LEFT,
    LEVEL_BORDER_SIDE_WALL_RIGHT
} LevelBorderSide;

typedef struct
{
    uint16_t width_tiles, height_tiles;
    LevelSkipBorder skip_border;
    LEVEL_ORIENTATION level_orientation;
    uint8_t background_indices[BACKGROUND_MAX]; /* Indices de bgname, empezando en 0 */
    uint8_t background_count;                   /* 0 = usar todos los fondos del nivel */
    BackgroundLayout background_layout;
    MiscObject miscObjects[ARRAY_TWENTY];
    Enemy enemies[MAX_ROOM_ENEMIES];
    RGBColor background_color;
    uint8_t use_background_color; /* 1 para usar color en lugar de bg_tile */
} LEVEL_DATA;

typedef struct
{
    char tilename[ARRAY_TWENTY];
    char bgname[BACKGROUND_MAX][ARRAY_TWENTY];
    LevelDoor enter_door;
    LevelDoor exit_door;
    RGBColor background_color;
    uint8_t use_background_color; /* Valor por defecto para las habitaciones sin override */
    LEVEL_DATA level_data[LEVEL_MAX_ROOMS];
    uint8_t rooms; // Max 10
} LEVEL_WORLD;

/* Resultado de evaluar una transición (puerta o borde de pantalla) */
typedef struct
{
    uint8_t triggered;          /* 1 si se activó cambio de cuarto o nivel */
    uint8_t target_level;       /* Nivel de destino (1..LEVELS_COUNT) */
    uint8_t target_room;        /* Cuarto de destino (1..rooms) */
    uint8_t spawn_at_exit;      /* 1 si Many debe aparecer del lado de salida, 0 si del lado de entrada */
    int32_t custom_spawn_x;     /* Coordenada X forzada (-1 si no aplica) */
    int32_t custom_spawn_y;     /* Coordenada Y forzada (-1 si no aplica) */
    DoorTransitionType door_transition; /* TRANSITION_ENTER_DOOR, TRANSITION_EXIT_DOOR o TRANSITION_NONE */
    int8_t transition_door_idx; /* Índice de la puerta involucrada en la transición */
} LevelTransitionResult;

/* Retorna el tema de texturas estático por defecto para niveles */
const LevelThemeTextures *level_manager_get_default_theme(void);

/* Retorna el puntero único estático al nivel actual (evita reservar ~8.5KB en el stack) */
DynamicLevel *level_manager_get_current_level(void);

/* Retorna el arreglo de enemigos de la sala actual y la cantidad configurada */
Enemy *level_manager_get_current_enemies(uint8_t *out_count);

/* Carga el tileset (con cache VRAM), fondos y construye el cuarto actual */
int level_manager_load_room(uint8_t currentLevel, uint8_t currentRoom);

void level_manager_invalidate_texture_cache(void);

/* Copia el progreso en memoria; cargarlo antes de construir una room lo aplica al entrar. */
int level_manager_set_progress_state(const LevelProgress *progress);
int level_manager_get_progress_state(LevelProgress *progress);
uint8_t level_manager_progress_has(uint16_t progress_id);
void level_manager_progress_set(uint16_t progress_id);
void level_manager_progress_clear(uint16_t progress_id);

/* Aplica acciones de eventos dirigidas a entidades u objetos de una sala */
void level_manager_apply_entity_visibility(uint8_t level, uint8_t room, uint16_t entity_id, uint8_t visible);
void level_manager_apply_object_state(uint8_t level, uint8_t room, uint16_t object_id, uint8_t active);
void level_manager_apply_room_event_actions(uint8_t currentLevel, uint8_t currentRoom);

/* Cambia una abertura desde el update. En otras rooms requiere progress_id para aplicarla al entrar. */
/* Rechaza cerrar una abertura ocupada por Many o cambiar lados omitidos por skip_border. */
int level_manager_set_opening_active(uint8_t level, uint8_t room, LevelBorderSide side,
                                     uint8_t opening_index, uint8_t active);

/* Detecta zonas de activacion y actualiza la animacion.
 * Devuelve 1 mientras una abertura se esta animando.
 * out_message recibe el texto opcional al entrar en una zona.
 * out_opening_id recibe el ID estable de la abertura activada.
 */
uint8_t level_manager_update_opening_activations(
    const MANY_OBJECT *many_ptr,
    const char **out_message,
    uint16_t *out_opening_id);

/* Posiciona a Many según de dónde viene (inicio, nivel anterior/siguiente o hueco personalizado) */
void level_manager_spawn_player(uint8_t currentLevel, uint8_t currentRoom,
                                uint8_t spawn_at_exit,
                                int32_t custom_spawn_x, int32_t custom_spawn_y);

/* Evalúa colisiones de Many con puertas y bordes de sala utilizando aritmética entera (sin floats) */
LevelTransitionResult level_manager_check_transitions(uint8_t currentLevel, uint8_t currentRoom);

/* Ejecuta la animación y desplazamiento automático de Many al cruzar una puerta */
void level_manager_play_door_transition(const LevelTransitionResult *transition_info);

void level_draw(uint8_t currentLevel, uint8_t currentRoom, DynamicLevel *level, const LevelThemeTextures *theme);
/* Renderiza las entidades específicas de la sala actual (misceláneos, reliquias, enemigos y combate) */
void level_manager_render_entities(uint8_t currentLevel, uint8_t currentRoom, int32_t cam_x, int32_t cam_y, MANY_OBJECT *many_ptr);

/* Retorna 1 si hay un jefe reproduciendo su animación de muerte en la sala actual */
uint8_t level_manager_is_boss_death_active(void);

int level_manager_request_opening_state(uint8_t level, uint8_t room, LevelBorderSide side, uint8_t opening_index, uint8_t active);