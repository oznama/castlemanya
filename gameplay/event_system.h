#pragma once

#include <stdint.h>
#include "../helpers/level/level_progress.h"

#define EVENT_MAX_CONDITIONS_PER_RULE 4
#define EVENT_MAX_ACTIONS_PER_RULE 4
#define EVENT_MAX_TARGET_ENTITIES 8
#define EVENT_MAX_RULES_TOTAL 32
#define EVENT_MAX_TRACKED_DEFEATED_ENTITIES 32
#define EVENT_MAX_PERSISTENT_COUNTERS 8
#define EVENT_SAVE_VERSION 1

/* Tipos de hechos que puede emitir el juego */
typedef enum
{
    GAME_EVENT_FACT_NONE = 0,
    GAME_EVENT_FACT_ROOM_ENTER,
    GAME_EVENT_FACT_OPENING_MESSAGE_ACK,
    GAME_EVENT_FACT_CONVERSATION_ACK,
    GAME_EVENT_FACT_ENEMY_DEFEATED,
    GAME_EVENT_FACT_ITEM_COLLECTED
} GameEventFactType;

/* Identificadores estables de aberturas configuradas */
typedef enum
{
    OPENING_ID_NONE = 0,
    OPENING_ID_L1_R4_BELMONT = 1041
} GameOpeningId;

/* Identificadores estables de entidades para eventos */
typedef enum
{
    ENTITY_ID_NONE = 0,
    ENTITY_ID_L1_R3_OZIEL = 1031,
    ENTITY_ID_L1_R3_IORI_HIDEOUT_KEY = 1032,
    ENTITY_ID_L2_R1_BAT_1 = 2011,
    ENTITY_ID_L2_R1_BAT_2 = 2012,
    ENTITY_ID_L2_R1_BAT_3 = 2013,
    ENTITY_ID_L2_R1_BAT_4 = 2014,
    ENTITY_ID_L2_R1_BAT_5 = 2015,
    ENTITY_ID_L2_R1_BAT_6 = 2016,
    ENTITY_ID_L2_R1_POTION = 2017,
    ENTITY_ID_L2_R6_FLYING_DEMON = 2052,
    ENTITY_ID_L2_R6_POTION = 2055,
    ENTITY_ID_L2_R6_IORI = 2061,
    ENTITY_ID_RELIQ_VAMPIRE_KILLER = 2062,
    ENTITY_ID_L2_R7_LIFEUP = 2076,
    ENTITY_ID_RELIQ_DOBLE_JUMP = 2077,
    ENTITY_ID_RELIQ_HIGH_JUMP = 2078
} GameEntityId;

/* Identificadores estables de reglas de evento */
typedef enum
{
    EVENT_RULE_NONE = 0,
    EVENT_RULE_L1_SHOW_OZIEL = 1001,
    EVENT_RULE_L1_REVEAL_IORI_HIDEOUT_KEY = 1007,
    EVENT_RULE_L1_OZIEL_DIALOG_01_READ = 1002,
    EVENT_RULE_L1_OZIEL_DIALOG_02_READ = 1003,
    EVENT_RULE_L1_OZIEL_DIALOG_03_READ = 1004,
    EVENT_RULE_L1_OZIEL_DIALOG_04_READ = 1005,
    EVENT_RULE_L1_OZIEL_DIALOG_05_READ = 1006,
    EVENT_RULE_L2_UNLOCK_POTION = 2001,
    EVENT_RULE_L2_IORI_DEFEATED = 2002,
    EVENT_RULE_L2_IORI_ROOM_ENTER = 2003,
    EVENT_RULE_L2_UNLOCK_DEMON_POTION = 2004,
    EVENT_RULE_L2_IORI_DEFEATED_OBJECTS = 2005,
} GameEventRuleId;

/* Estructura acotada que transporta la identidad y origen de cada hecho */
typedef struct
{
    GameEventFactType type;
    uint8_t level;
    uint8_t room;
    uint16_t entity_id; /* ID de abertura, enemigo u objeto */
    uint8_t subtype;    /* EnemyType o MISC_TYPE */
    uint8_t value;      /* Valor o dato adicional (ej. oro) */
} GameEventFact;

typedef void (*GameEventFactListener)(const GameEventFact *fact);

/* ========================================================================= */
/* CONDICIONES Y PREDICADOS                                                  */
/* Alcance lógico: conjunción AND por regla.                                 */
/* Para alternativas disyuntivas (OR), se definen reglas independientes que   */
/* aplican la misma acción o activan el mismo flag (forma normal disyuntiva). */
/* ========================================================================= */

typedef enum
{
    EVENT_COND_NONE = 0,
    EVENT_COND_FACT_OCCURRED,
    EVENT_COND_FLAG_ACTIVE,
    EVENT_COND_ALL_ENTITIES_DEFEATED
} GameEventConditionType;

typedef struct
{
    GameEventFactType fact_type;
    uint8_t level;      /* 0 = cualquier nivel */
    uint8_t room;       /* 0 = cualquier sala */
    uint16_t entity_id; /* 0 = cualquier ID de entidad/abertura */
} GameEventFactFilter;

typedef struct
{
    uint16_t flag_id;
    uint8_t expected_value; /* 1 = activo, 0 = inactivo */
} GameEventFlagCondition;

typedef struct
{
    uint8_t entity_count;
    uint16_t entity_ids[EVENT_MAX_TARGET_ENTITIES];
} GameEventAllDefeatedCondition;

typedef struct
{
    GameEventConditionType type;
    union
    {
        GameEventFactFilter fact;
        GameEventFlagCondition flag;
        GameEventAllDefeatedCondition all_defeated;
    } data;
} GameEventCondition;

/* ========================================================================= */
/* ACCIONES                                                                  */
/* ========================================================================= */

typedef enum
{
    EVENT_ACTION_NONE = 0,
    EVENT_ACTION_SET_FLAG,
    EVENT_ACTION_SET_ENTITY_VISIBILITY,
    EVENT_ACTION_ENABLE_OBJECT,
    EVENT_ACTION_COMPLETE_EVENT,
    EVENT_ACTION_SET_OPENING_ACTIVE
} GameEventActionType;

typedef struct
{
    uint16_t flag_id;
    uint8_t value; /* 1 = activar, 0 = desactivar */
} GameEventFlagAction;

typedef struct
{
    uint8_t level;
    uint8_t room;
    uint16_t entity_id;
    uint8_t visible; /* 1 = visible/activo, 0 = oculto/inactivo */
} GameEventEntityVisibilityAction;

typedef struct
{
    uint8_t level;
    uint8_t room;
    uint16_t object_id;
    uint8_t active; /* 1 = habilitado/activo, 0 = deshabilitado */
} GameEventObjectAction;

typedef struct
{
    uint16_t target_event_id;
} GameEventChainAction;

typedef enum
{
    GAME_EVENT_OPENING_WALL_LEFT = 0,
    GAME_EVENT_OPENING_WALL_RIGHT
} GameEventOpeningSide;

typedef struct
{
    uint8_t level;
    uint8_t room;
    GameEventOpeningSide side;
    uint8_t opening_index;
    uint8_t active;
} GameEventOpeningAction;

typedef struct
{
    GameEventActionType type;
    union
    {
        GameEventFlagAction flag;
        GameEventEntityVisibilityAction entity_visibility;
        GameEventObjectAction object_state;
        GameEventChainAction chain_event;
        GameEventOpeningAction opening_state;
    } data;
} GameEventAction;

/* ========================================================================= */
/* REGLAS ESTÁTICAS DE EVENTO                                                */
/* ========================================================================= */

typedef enum
{
    EVENT_EXEC_ONCE = 0,
    EVENT_EXEC_REPEATABLE = 1
} GameEventExecutionPolicy;

typedef struct
{
    uint16_t id;                               /* Identificador estable unico */
    GameEventExecutionPolicy execution_policy; /* ONCE o REPEATABLE */
    uint16_t persistence_flag;                 /* LevelProgressId para persistir si ONCE */
    uint8_t condition_count;                   /* Cantidad de condiciones (conjunción AND) */
    GameEventCondition conditions[EVENT_MAX_CONDITIONS_PER_RULE];
    uint8_t action_count; /* Cantidad de acciones a ejecutar */
    GameEventAction actions[EVENT_MAX_ACTIONS_PER_RULE];
} GameEventRule;

/* ========================================================================= */
/* ESTADO RUNTIME Y PERSISTENCIA                                             */
/* ========================================================================= */

typedef struct
{
    uint16_t rule_id;
    uint8_t completed;       /* 1 si la regla ya se ejecuto y no debe repetirse */
    uint8_t execution_count; /* Cantidad de veces que se ha ejecutado */
} GameEventRuleState;

typedef struct
{
    uint8_t level;
    uint8_t room;
    uint16_t entity_id;
} GameEventDefeatedRecord;

typedef struct
{
    uint16_t counter_id;
    uint16_t value;
} GameEventPersistentCounter;

typedef struct
{
    uint8_t version;
    uint8_t counter_count;
    GameEventPersistentCounter counters[EVENT_MAX_PERSISTENT_COUNTERS];
} GameEventSaveData;

typedef uint8_t (*GameEventProgressQueryFn)(uint16_t flag_id);
typedef void (*GameEventProgressSetFn)(uint16_t flag_id, uint8_t value);
typedef void (*GameEventActionHandler)(const GameEventAction *action);

/* Ciclo de vida y emision de hechos */
void event_system_init(void);
void event_system_emit(const GameEventFact *fact);
void event_system_set_listener(GameEventFactListener listener);
const GameEventFact *event_system_get_last_fact(void);
uint32_t event_system_get_emit_count(void);

/* Constructores de hechos con validacion de origen */
GameEventFact game_event_fact_room_enter(uint8_t level, uint8_t room);
GameEventFact game_event_fact_opening_message_ack(uint8_t level, uint8_t room, uint16_t opening_id);
GameEventFact game_event_fact_conversation_ack(uint8_t level, uint8_t room, uint16_t dialog_id);
GameEventFact game_event_fact_enemy_defeated(uint8_t level, uint8_t room, uint16_t enemy_id, uint8_t enemy_type);
GameEventFact game_event_fact_item_collected(uint8_t level, uint8_t room, uint16_t item_id, uint8_t item_type, uint8_t value);

/* Constructores de condiciones */
GameEventCondition game_event_cond_fact(GameEventFactType fact_type, uint8_t level, uint8_t room, uint16_t entity_id);
GameEventCondition game_event_cond_flag(uint16_t flag_id, uint8_t expected_value);
GameEventCondition game_event_cond_all_defeated(const uint16_t *entity_ids, uint8_t entity_count);

/* Constructores de acciones */
GameEventAction game_event_action_set_flag(uint16_t flag_id, uint8_t value);
GameEventAction game_event_action_set_entity_visibility(uint8_t level, uint8_t room, uint16_t entity_id, uint8_t visible);
GameEventAction game_event_action_enable_object(uint8_t level, uint8_t room, uint16_t object_id, uint8_t active);
GameEventAction game_event_action_set_opening_active(uint8_t level, uint8_t room, GameEventOpeningSide side, uint8_t opening_index, uint8_t active);
GameEventAction game_event_action_complete_event(uint16_t target_event_id);

/* Validacion y registro estatico */
int event_system_validate_rules(const GameEventRule *rules, uint8_t rule_count);
int event_system_register_rules(const GameEventRule *rules, uint8_t rule_count);
const GameEventRule *event_system_get_rule(uint16_t rule_id);
const GameEventRule *event_system_get_rule_by_index(uint8_t index);
uint8_t event_system_get_rule_count(void);

/* Configuracion de manejadores de progreso y acciones */
void event_system_set_progress_handlers(GameEventProgressQueryFn query_fn, GameEventProgressSetFn set_fn);
void event_system_set_action_handler(GameEventActionHandler handler);

/* Evaluacion reactiva de hechos */
uint8_t event_system_process_fact(const GameEventFact *fact);

/* Consulta y gestion de estado runtime */
const GameEventRuleState *event_system_get_rule_state(uint16_t rule_id);
uint8_t event_system_is_rule_completed(uint16_t rule_id);
uint8_t event_system_is_entity_defeated(uint8_t level, uint8_t room, uint16_t entity_id);
uint8_t event_system_get_defeated_count(void);
void event_system_clear_room_defeats(uint8_t level, uint8_t room);
void event_system_reset_defeated_entities(void);

/* Contadores persistentes versionados */
uint16_t event_system_get_counter(uint16_t counter_id);
void event_system_set_counter(uint16_t counter_id, uint16_t value);
void event_system_increment_counter(uint16_t counter_id);
int event_system_export_save_data(GameEventSaveData *out_data);
int event_system_import_save_data(const GameEventSaveData *in_data);

/* Definiciones estáticas globales por defecto para el juego */
const GameEventRule *event_system_get_default_rules(uint8_t *out_count);
