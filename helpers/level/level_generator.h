#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "../../engine/cd_loader.h"
#include "../utils.h"

#define TILE_SIZE 16

/* Limites seguros de tamano de mapa en tiles para la PS1 (RAM 2MB)
 * 128 x 64 tiles = 8,192 bytes (~8 KB de RAM por nivel),
 * equivale a 2048 x 1024 pixeles (6.4 pantallas de ancho x 4.2 pantallas de alto).
 */
#define LEVEL_MAX_WIDTH 128
#define LEVEL_MAX_HEIGHT 64

#define BACKGROUND_MAX 4
#define LEVEL_MAX_DOORS 8
#define LEVEL_MAX_OPENINGS 4
#define LEVEL_MAX_ELEMENTS 16

typedef enum
{
    LEVEL_VERTICAL,
    LEVEL_HORIZONTAL
} LEVEL_ORIENTATION;

typedef enum
{
    STAIRWAY_LEFT,
    STAIRWAY_RIGHT
} STAIRWAY_DIRECTION;

typedef enum
{
    BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC_VERTICAL_IMAGES,
    BACKGROUND_LAYOUT_HORIZONTAL_ALTERNATE,
    BACKGROUND_LAYOUT_VERTICAL_ALTERNATE,
    BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC,
    BACKGROUND_LAYOUT_VERTICAL_MOSAIC
} BackgroundLayout;

/* Tipos de colision y comportamiento de cada celda del tilemap */
typedef enum
{
    TILE_COLL_NONE = 0,         /* Espacio libre / fondo sin colision */
    TILE_COLL_SOLID = 1,        /* Solido completo: bloquea piso, pared y techo */
    TILE_COLL_ONEWAY = 2,              /* Plataforma atravesable desde abajo (semi-solida) */
    TILE_COLL_STAIR_LEFT = 3,          /* Escalon/rampa sube hacia la izquierda (\) */
    TILE_COLL_STAIR_RIGHT = 4,         /* Escalon/rampa sube hacia la derecha (/) */
    TILE_COLL_SLOPE_LEFT_HIGH = 5,     /* Mitad alta de rampa 2:1 que sube a la izquierda */
    TILE_COLL_SLOPE_LEFT_LOW = 6,      /* Mitad baja de rampa 2:1 que sube a la izquierda */
    TILE_COLL_SLOPE_RIGHT_HIGH = 7,    /* Mitad alta de rampa 2:1 que sube a la derecha */
    TILE_COLL_SLOPE_RIGHT_LOW = 8      /* Mitad baja de rampa 2:1 que sube a la derecha */
} TileCollisionType;

typedef enum
{
    TILE_ORIENTATION_NORMAL = 0,
    TILE_ORIENTATION_HORIZONTAL = 1,
    TILE_ORIENTATION_VERTICAL = 2,
    TILE_ORIENTATION_HORIZONTAL_VERTICAL = 3
} TileOrientation;

/* Definicion de textura / coordenadas UV en el tileset.tim (16x16 cada tile) */
typedef struct
{
    uint8_t u;
    uint8_t v;
    TileCollisionType collision;
    uint8_t custom_z;
    uint8_t flip_u;
} TileTextureDef;

/* Estructura para configurar texturas del generador */
typedef struct
{
    TileTextureDef floor_tile;          /* Textura para pisos */
    TileTextureDef filled_tile;         /* Textura para relleno */
    TileTextureDef wall_tile;           /* Textura para paredes laterales */
    TileTextureDef ceiling_tile;        /* Textura para techo */
    TileTextureDef pltfrme_tile;        /* Textura base para bordes de plataforma */
    TileTextureDef pltfrmf_tile;        /* Textura para plataformas relleno */
    TileTextureDef hille_tile;          /* Textura base para bordes de colina */
    TileTextureDef hillef1_tile;         /* Textura base para bordes relleno 1 de colina */
    TileTextureDef hillef2_tile;         /* Textura base para bordes relleno 2 de colina */
    TileTextureDef hillf_tile;          /* Textura para colina relleno */
    TileTextureDef hillb_tile;          /* Textura para colina base */
    TileTextureDef stairway_tile;       /* Textura base para escalones */
    TileTextureDef stairwayb_tile;      /* Textura base para escalones inferiores */
    TileTextureDef stairwayf_tile;      /* Textura para relleno escalones */
    TileTextureDef slopeh_tile;          /* Textura para rampa media alta */
    TileTextureDef slopel_tile;          /* Textura para rampa media baja */
    TileTextureDef slopef_tile;          /* Textura para rampa relleno */
    TileTextureDef innercorner_tile;    /* Textura para esquina interna */
    TileTextureDef bg_tile;             /* Textura opcional para fondo (o aire) */
    uint8_t use_bg_tile;                /* 1 para rellenar el fondo con bg_tile */
} LevelThemeTextures;

/* Datos de cada celda del nivel */
typedef struct
{
    uint8_t u;              /* Coord U en tileset.tim */
    uint8_t v;              /* Coord V en tileset.tim */
    uint8_t collision_type; /* Valor de TileCollisionType */
    uint8_t active : 1;     /* 1 si tiene tile renderizable, 0 si aire vacio */
    uint8_t flip_u : 1;     /* 1 para reflejar la textura horizontalmente */
    uint8_t orientation : 2; /* TileOrientation */
    uint8_t custom_z;        /* Valor Z personalizado; 0 = usar valor por defecto */
} LevelTile;

/* Camara 2D con scroll y limites */
typedef struct
{
    int32_t x;          /* Posicion X en pixeles del mundo */
    int32_t y;          /* Posicion Y en pixeles del mundo */
    int32_t viewport_w; /* Ancho de pantalla (320) */
    int32_t viewport_h; /* Alto de pantalla (240) */
} LevelCamera;

/* Hueco / abertura configurable en un borde del nivel */
typedef struct
{
    uint16_t id;          /* ID estable unico de la abertura */
    uint16_t start;       /* Tile inicial del hueco en el eje correspondiente */
    uint16_t size;        /* Tamano del hueco en tiles */
    uint8_t active;       /* 1 si la abertura esta habilitada, 0 si no */
    uint8_t target_room;  /* 0 = automatico, >0 = habitacion especifica */
    uint8_t target_level; /* 0 = mismo nivel, >0 = nivel especifico */
    int16_t target_x;     /* Posicion X destino (-1 = automatica) */
    int16_t target_y;     /* Posicion Y destino (-1 = automatica) */
    uint16_t progress_id; /* Progreso que guarda el estado de esta abertura */

    uint8_t activation_enabled; /* 1 si la abertura tiene zona de activacion */
    uint16_t activation_x;      /* Centro de la zona, en pixeles del mundo */
    uint16_t activation_y;      /* Centro de la zona, en pixeles del mundo */
    uint16_t activation_half_width;  /* Mitad del ancho de la zona, en pixeles */
    uint16_t activation_half_height; /* Mitad del alto de la zona, en pixeles */
    uint16_t required_progress_id;   /* Progreso requerido; 0 = sin requisito */
    const char *activation_message;  /* Texto opcional; NULL = sin mensaje */
} BorderOpening;

/* Configuracion avanzada de bordes con soporte para omitir bordes completos
 * o definir huecos/aberturas de tamano y posicion personalizada.
 */
typedef struct
{
    uint8_t skip_floor;
    uint8_t skip_ceiling;
    uint8_t skip_wall_left;
    uint8_t skip_wall_right; /* Se preserva el nombre original para compatibilidad */

    /* Huecos / aberturas personalizadas en cada borde (tamano y posicion en tiles) */
    BorderOpening floor_openings[LEVEL_MAX_OPENINGS];
    uint8_t floor_openings_count;

    BorderOpening ceiling_openings[LEVEL_MAX_OPENINGS];
    uint8_t ceiling_openings_count;

    BorderOpening wall_left_openings[LEVEL_MAX_OPENINGS];
    uint8_t wall_left_openings_count;

    BorderOpening wall_right_openings[LEVEL_MAX_OPENINGS];
    uint8_t wall_right_openings_count;
} LevelSkipBorder;

typedef LevelSkipBorder LevelBorderConfig;

/* Tipos de puertas en el nivel */
typedef enum
{
    DOOR_TYPE_GENERIC = 0,
    DOOR_TYPE_ENTER   = 1,
    DOOR_TYPE_EXIT    = 2
} LevelDoorType;

/* Estructura para configurar una puerta en el nivel */
typedef struct
{
    int32_t x;             /* Posicion X en pixeles del mundo */
    int32_t y;             /* Posicion Y en pixeles del mundo */
    uint8_t rotateu;       /* 0: orientacion normal, 1: volteada horizontalmente */
    uint8_t open;          /* 0: cerrada, 1: abierta */
    uint8_t active;        /* 1 si la puerta esta configurada/activa, 0 si no */
    uint8_t current_frame; /* Frame actual de animacion de la puerta */
    uint8_t timer;         /* Timer para avance de frame */
    uint8_t type;          /* LevelDoorType (DOOR_TYPE_GENERIC, DOOR_TYPE_ENTER, DOOR_TYPE_EXIT) */
    int16_t target_room;   /* Habitacion de destino (-1 para no configurada o segun logica global) */
    int16_t target_level;  /* Nivel de destino (-1 para no configurado o segun logica global) */
    int16_t target_x;      /* Posicion X destino (-1 = automatica) */
    int16_t target_y;      /* Posicion Y destino (-1 = automatica) */
} LevelDoor;

/* Region decorativa transparente sin colision que puede danar a Many. */
typedef struct
{
    uint16_t tx;
    uint16_t ty;
    uint16_t width_tiles;
    uint16_t height_tiles;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint16_t damage;
    uint8_t active;
} LevelElement;

/* Estructura principal del nivel dinamico */
typedef struct
{
    uint16_t width;                        /* Ancho del nivel en tiles */
    uint16_t height;                       /* Alto del nivel en tiles */
    uint32_t pixel_width;                  /* Ancho en pixeles (width * TILE_SIZE) */
    uint32_t pixel_height;                 /* Alto en pixeles (height * TILE_SIZE) */
    LEVEL_ORIENTATION level_orientation;
    CD_TEXTURE *tileset;                   /* Puntero a la textura del tileset */
    CD_TEXTURE background[BACKGROUND_MAX]; /* Texturas para fondos */
    uint8_t background_count;
    BackgroundLayout background_layout;
    TileTextureDef bg_tile;
    uint8_t use_bg_tile;
    RGBColor background_color;
    uint8_t use_background_color;
    LevelCamera camera;                                 /* Camara asociada al nivel */
    LevelTile tiles[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH]; /* Celdas del nivel */

    /* Coleccion de puertas del nivel dinamico */
    LevelDoor doors[LEVEL_MAX_DOORS];
    uint8_t door_count;

    /* Regiones transparentes decorativas o peligrosas */
    LevelElement elements[LEVEL_MAX_ELEMENTS];
    uint8_t element_count;
} DynamicLevel;

/* ========================================================================= */
/* FUNCIONES DE CREACION Y CONFIGURACION DEL NIVEL                          */
/* ========================================================================= */

/**
 * Inicializa un nivel dinamico con ancho y alto en tiles y la textura del tileset.
 * Si width o height exceden LEVEL_MAX_WIDTH/HEIGHT, se acotan al maximo seguro.
 */
void level_init(DynamicLevel *level, uint16_t width_tiles, uint16_t height_tiles, LEVEL_ORIENTATION level_orientation, CD_TEXTURE *tileset_tim);

/**
 * Limpia todo el nivel dejandolo vacio (aire / sin colision).
 */
void level_clear(DynamicLevel *level);

/**
 * Establece un tile individual en coordenadas de tile (tx, ty).
 */
void level_set_tile(DynamicLevel *level, uint16_t tx, uint16_t ty, TileTextureDef tile_def);

/**
 * Coloca un tile individual y aplica espejos de dibujado/colision.
 */
void level_add_tile(DynamicLevel *level, uint16_t tx, uint16_t ty,
                    TileTextureDef tile, TileOrientation orientation);

void level_set_background(DynamicLevel *level,
                          CD_TEXTURE background_tim[BACKGROUND_MAX],
                          uint8_t count,
                          BackgroundLayout layout);

/* Prioriza un color solido sobre el tile de fondo del tema. */
void level_set_background_color(DynamicLevel *level, RGBColor color);

/**
 * Limpia todas las puertas registradas en el nivel.
 */
void level_clear_doors(DynamicLevel *level);

/**
 * Agrega una puerta al array de puertas del nivel.
 * Retorna el indice asignado o -1 si se alcanzo el maximo.
 */
int8_t level_add_door(DynamicLevel *level, int32_t x, int32_t y, uint8_t rotateu, uint8_t open, uint8_t type);

/**
 * Obtiene un puntero a una puerta por indice en el array.
 */
LevelDoor *level_get_door(DynamicLevel *level, uint8_t index);

/**
 * Obtiene la primera puerta que coincida con el tipo dado (ej. DOOR_TYPE_ENTER o DOOR_TYPE_EXIT).
 * Retorna NULL si no se encuentra ninguna activa.
 */
LevelDoor *level_get_door_by_type(DynamicLevel *level, uint8_t type);

/**
 * Helpers de conveniencia para obtener la puerta de entrada y de salida.
 */
LevelDoor *level_get_enter_door(DynamicLevel *level);
LevelDoor *level_get_exit_door(DynamicLevel *level);

/**
 * Configura la posicion y propiedades de la puerta de entrada (agrega o actualiza en el array).
 */
void level_set_enter_door(DynamicLevel *level, const LevelDoor *door_config);

/**
 * Configura la posicion y propiedades de la puerta de salida (agrega o actualiza en el array).
 */
void level_set_exit_door(DynamicLevel *level, const LevelDoor *door_config);

/**
 * Helpers para anadir huecos / aberturas personalizadas a los bordes.
 */
void level_border_add_floor_opening(LevelSkipBorder *border, uint16_t start_tx, uint16_t size_tx);
void level_border_add_ceiling_opening(LevelSkipBorder *border, uint16_t start_tx, uint16_t size_tx);
void level_border_add_wall_left_opening(LevelSkipBorder *border, uint16_t start_ty, uint16_t size_ty);
void level_border_add_wall_right_opening(LevelSkipBorder *border, uint16_t start_ty, uint16_t size_ty);

/**
 * Busca una abertura activa en una lista que contenga la posicion dada en tiles.
 * Retorna puntero a la abertura o NULL si ninguna coincide.
 */
const BorderOpening *level_border_find_opening_at(const BorderOpening *openings, uint8_t count, uint16_t pos);
bool level_border_has_opening_at(const BorderOpening *openings, uint8_t count, uint16_t pos);

/**
 * Genera el perimetro del nivel: piso, techo y paredes con sus respectivas texturas.
 * floor_thickness: grosor del piso en tiles (ej. 2 o 3)
 * ceiling_thickness: grosor del techo en tiles (ej. 1 o 2)
 * wall_thickness: grosor de paredes laterales en tiles (ej. 1 o 2)
 */
void level_build_border(DynamicLevel *level,
                        TileTextureDef floor_tile, uint8_t floor_thickness,
                        TileTextureDef ceiling_tile, uint8_t ceiling_thickness,
                        TileTextureDef wall_tile, uint8_t wall_thickness,
                        TileTextureDef filled_tile,
                        LevelSkipBorder skip_border);

/**
 * Crea una plataforma horizontal en coordenadas de tile (tx, ty) de longitud 'length_tiles'.
 * is_oneway: true si es atravesable desde abajo (semi-solida), false si es bloque solido.
 */
void level_add_platform(DynamicLevel *level, uint16_t tx, uint16_t ty, uint16_t length_tiles,
                        TileTextureDef pltfrme_tile,
                        TileTextureDef pltfrmf_tile,
                        bool is_oneway);

/**
 * Crea una pared vertical o columna en coordenadas de tile (tx, ty) de altura 'height_tiles'.
 */
void level_add_wall(DynamicLevel *level, uint16_t tx, uint16_t ty, uint16_t width_tiles, uint16_t height_tiles,
                    TileTextureDef hill_tile,
                    uint8_t use_top_tile, TileTextureDef hill_top_tile,
                    uint8_t use_down_tile, TileTextureDef hill_down_tile);

/**
 * Agrega una region rectangular transparente sin colision, renderizada en Z_TL_DECOR.
 * damage se aplica a Many mientras su caja de colision se superpone con la region.
 */
void level_add_element(DynamicLevel *level,
                       uint16_t tx, uint16_t ty,
                       uint16_t width_tiles, uint16_t height_tiles,
                       uint8_t r, uint8_t g, uint8_t b,
                       uint16_t damage);

/**
 * Crea una pendiente irregular entre (x_init, y_init) y (x_end, y_end).
 * slope_offset define los desplazamientos verticales relativos para cada columna.
 */
void level_add_irregular_slope(DynamicLevel *level,
                               uint16_t x_init, uint16_t x_end,
                               uint16_t y_init, uint16_t y_end,
                               const int8_t slope_offset[],
                               uint16_t slope_offset_count,
                               TileTextureDef stairway_tile,
                               TileTextureDef hill_tile,
                               TileTextureDef hillb_tile,
                               TileTextureDef filled_tile);

/**
 * Obtiene el mayor dano de los elementos que se superponen al AABB indicado.
 * out_source_x recibe el centro del elemento danino y puede ser NULL.
 */
uint16_t level_get_element_damage(const DynamicLevel *level,
                                  int32_t x, int32_t y,
                                  int32_t w, int32_t h,
                                  int32_t *out_source_x);

/**
 * Agrega una escalera con plataforma baja, escalones y plataforma alta.
 * tx, ty indican el inicio superior de la plataforma alta.
 * step_h: 0 conserva las alturas progresivas actuales; >0 usa la misma altura
 * total para todos los escalones, incluido el tile de rampa.
 * upper_h: 0 conserva la altura actual (steps + 1); >0 fija la altura de la
 * plataforma alta.
 * with_border_filled: rellena el borde vertical de la plataforma baja con
 * las variantes de borde de colina.
 * direction: STAIRWAY_LEFT (sube hacia la izquierda) o STAIRWAY_RIGHT (sube hacia la derecha).
 */
void level_add_stairway(DynamicLevel *level, const LevelThemeTextures *theme,
                        uint16_t tx, uint16_t ty,
                        uint16_t lower_w, uint16_t lower_h,
                        uint8_t steps, uint16_t step_h,
                        uint16_t base_w, uint16_t upper_h,
                        uint8_t with_base, uint8_t with_border, uint8_t with_border_filled,
                        STAIRWAY_DIRECTION direction);

/**
 * Rellena un area rectangular de tiles con una definicion de textura/colision.
 */
void level_fill_rect(DynamicLevel *level, uint16_t tx, uint16_t ty, uint16_t w_tiles, uint16_t h_tiles,
                     TileTextureDef tile_def);

/**
 * Generador procedural/estilo plantilla: genera la base del nivel.
 */
void level_generate_base(DynamicLevel *level, uint16_t width_tiles, uint16_t height_tiles, LEVEL_ORIENTATION level_orientation,
                         CD_TEXTURE *tileset_tim, const LevelThemeTextures *theme, LevelSkipBorder skip_border);

/* ========================================================================= */
/* FUNCIONES DE CAMARA Y SCROLL                                              */
/* ========================================================================= */

/**
 * Actualiza la camara para seguir a una entidad (ej. Many) centrandola en pantalla
 * y respetando estrictamente los limites del nivel en X e Y.
 * target_x, target_y: posicion mundial de la entidad (en pixeles).
 * target_w, target_h: dimensiones de la entidad.
 */
void level_update_camera(DynamicLevel *level, int32_t target_x, int32_t target_y, int32_t target_w, int32_t target_h);

/**
 * Obtiene la posicion actual de la camara.
 */
void level_get_camera_pos(const DynamicLevel *level, int32_t *out_cam_x, int32_t *out_cam_y);

/**
 * Establece directamente la posicion de la camara respetando los limites del nivel.
 */
void level_set_camera_pos(DynamicLevel *level, int32_t cam_x, int32_t cam_y);

/* ========================================================================= */
/* RENDERIZADO OPTIMIZADO (FRUSTUM CULLING)                                  */
/* ========================================================================= */

/**
 * Renderiza unicamente los tiles visibles dentro del viewport de la camara,
 * transformando coordenadas de mundo a coordenadas de pantalla (world_x - cam_x).
 */
void level_render(const DynamicLevel *level);

/* ========================================================================= */
/* DETECCION Y RESOLUCION DE COLISIONES                                      */
/* ========================================================================= */

/**
 * Obtiene el tipo de colision en un tile especifico.
 */
TileCollisionType level_get_tile_collision(const DynamicLevel *level, int32_t tx, int32_t ty);

/**
 * Obtiene la altura del piso en pixeles para una coordenada horizontal x (en pixeles del mundo).
 * Si hay una rampa cercana debajo de feet_y, calcula su altura exacta para
 * pendientes de 45 o 2:1.
 * Retorna true si se encontro una superficie de rampa y escribe en *out_floor_y.
 */
bool level_get_stair_surface_y(const DynamicLevel *level, int32_t x, int32_t feet_y, int32_t *out_floor_y);

/**
 * Verifica si un punto en el mundo choca con un tile solido.
 */
bool level_point_is_solid(const DynamicLevel *level, int32_t world_x, int32_t world_y);

/**
 * Verifica si un rectangulo AABB (en coordenadas de mundo) colisiona con cualquier
 * solido del nivel o se sale de los limites del nivel.
 */
bool level_check_box_collision(const DynamicLevel *level, int32_t x, int32_t y, int32_t w, int32_t h);

/**
 * Resuelve el movimiento y las colisiones de un personaje con el nivel:
 * - Aplica y clamp los limites del nivel (izq, der, arriba, abajo).
 * - Detecta y bloquea choques con paredes laterales.
 * - Detecta y bloquea choques con techo.
 * - Detecta aterrizaje en piso o plataformas semi-solidas (one-way).
 *
 * *io_x, *io_y: posicion del personaje en pixeles (entrada y salida corregida).
 * *io_vx, *io_vy: velocidad del personaje (puesta a 0 al colisionar).
 * w, h: caja de colision del personaje.
 * is_grounded: salida booleana que indica si el personaje quedo pisando suelo/plataforma.
 */
void level_resolve_entity_collision(const DynamicLevel *level,
                                    int32_t *io_x, int32_t *io_y,
                                    int32_t *io_vx, int32_t *io_vy,
                                    int32_t w, int32_t h,
                                    int32_t ignored_oneway_ty,
                                    bool *is_grounded);
