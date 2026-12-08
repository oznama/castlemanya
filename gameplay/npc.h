#pragma once

#include <stdint.h>
#include "enemy.h"
#include "many.h"

/*
 * Limite y consulta de NPCs:
 * En el MVP, los NPCs se consultan directamente desde el arreglo de enemigos
 * de la habitacion activa (MAX_ROOM_ENEMIES = 12 en LEVEL_DATA), evitando
 * estructuras duplicadas, sincronizacion de posiciones o memoria dinamica.
 */

/* Margen de la zona de interaccion en el mundo (en pixeles) */
#define NPC_INTERACTION_MARGIN_X 32
#define NPC_INTERACTION_MARGIN_Y 24
#define NPC_INTERACTION_AUTO_MARGIN_X 96

/* Identificadores de retratos de NPCs para el banner superior */
typedef enum
{
    NPC_PORTRAIT_NONE = 0,
    NPC_PORTRAIT_MANY = 1,
    NPC_PORTRAIT_OZIEL = 2,
    NPC_PORTRAIT_IORI = 3
} NpcPortraitId;

/* Identificadores de dialogos asociados */
typedef enum
{
    NPC_DIALOG_NONE = 0,
    NPC_DIALOG_OZIEL_INTRO = 1,
    NPC_DIALOG_IORI_INTRO = 2
} NpcDialogId;

/* Informacion de un objetivo NPC interactuable detectado en el mundo */
typedef struct
{
    Enemy *enemy;              /* Puntero al enemigo interactuable en la sala */
    int16_t enemy_index;       /* Indice dentro de room_data->enemies */
    NpcDialogId dialog_id;     /* ID de dialogo a reproducir */
    NpcPortraitId portrait_id; /* ID del retrato a mostrar en el banner */
    int32_t distance_sq;       /* Distancia al cuadrado hasta Many */
} NpcInteractTarget;

/* Retorna 1 si el tipo de enemigo es un NPC que puede hablar, 0 en caso contrario */
uint8_t npc_is_talkable_type(EnemyType type);

/*
 * Obtiene el dialogo y retrato asociados a un NPC sin anadir campos extras a Enemy.
 * Retorna 1 si el enemigo tiene dialogo disponible, 0 en caso contrario.
 */
uint8_t npc_get_interaction_info(const Enemy *enemy, NpcDialogId *out_dialog_id, NpcPortraitId *out_portrait_id);

/*
 * Comprueba si el centro de Many esta dentro de la zona de interaccion del NPC.
 * Opcionalmente calcula y devuelve la distancia euclidiana al cuadrado (dist_sq).
 * Retorna 1 si esta dentro del alcance, 0 en caso contrario.
 */
uint8_t npc_is_in_interaction_range(const Enemy *enemy, const MANY_OBJECT *many_ptr, int32_t *out_dist_sq);

/*
 * Busca de forma determinista el NPC interactuable mas cercano a Many entre
 * los enemigos de la sala actual. En caso de empate en distancia, escoge el de menor indice.
 * Retorna 1 si encontro un NPC elegible al alcance y llena out_target; 0 si no hay ninguno.
 */
uint8_t npc_find_interactable(Enemy *enemies, uint8_t enemy_count, const MANY_OBJECT *many_ptr, NpcInteractTarget *out_target);

/*
 * Consulta los enemigos de la habitacion activa en level_manager y busca el NPC interactuable
 * mas cercano a Many dentro de la zona de interaccion.
 * Retorna 1 si encontro un NPC elegible al alcance; 0 en caso contrario.
 */
uint8_t npc_find_interactable_in_current_room(const MANY_OBJECT *many_ptr, NpcInteractTarget *out_target);

/*
 * Renderiza la indicacion visual de interaccion ("[X] HABLAR") encima del NPC
 * utilizando coordenadas de camara, solo si se encuentra dentro de la pantalla visible.
 */
void npc_render_prompt(const NpcInteractTarget *target, int32_t cam_x, int32_t cam_y);

/*
 * Inicia la conversacion con el NPC objetivo, actualizando su estado e invocando
 * el banner de dialogo.
 */
uint8_t npc_start_conversation(const NpcInteractTarget *target);

/*
 * Punto de acceso para renderizado de retratos: delega al módulo del personaje correspondiente
 * según el portrait_id (ej. ENEMY_OZIEL -> oziel_render_face).
 */
void npc_render_portrait(uint8_t portrait_id, int32_t x, int32_t y);

/*
 * Restablece el estado del NPC al finalizar la conversacion.
 */
void npc_end_conversation(Enemy *enemy);
