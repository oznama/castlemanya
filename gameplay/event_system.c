#include "event_system.h"
#include "../helpers/level/level_progress.h"

#include <stdio.h>
#include <string.h>

#ifdef __GNUC__
extern uint8_t level_manager_progress_has(uint16_t progress_id) __attribute__((weak));
extern void level_manager_progress_set(uint16_t progress_id) __attribute__((weak));
extern void level_manager_progress_clear(uint16_t progress_id) __attribute__((weak));
#else
extern uint8_t level_manager_progress_has(uint16_t progress_id);
extern void level_manager_progress_set(uint16_t progress_id);
extern void level_manager_progress_clear(uint16_t progress_id);
#endif

/* ========================================================================= */
/* ESTADO ESTÁTICO DE EVENTOS Y EVALUACIÓN                                    */
/* ========================================================================= */

static GameEventFactListener s_listener = NULL;
static GameEventFact s_last_fact;
static uint32_t s_emit_count = 0;

static GameEventRule s_rules[EVENT_MAX_RULES_TOTAL];
static GameEventRuleState s_rule_states[EVENT_MAX_RULES_TOTAL];
static uint8_t s_rule_count = 0;

static GameEventDefeatedRecord s_defeated_entities[EVENT_MAX_TRACKED_DEFEATED_ENTITIES];
static uint8_t s_defeated_count = 0;

static uint8_t s_current_level = 0;
static uint8_t s_current_room = 0;

static GameEventProgressQueryFn s_progress_query_fn = NULL;
static GameEventProgressSetFn s_progress_set_fn = NULL;
static LevelProgress s_internal_progress;

static GameEventActionHandler s_action_handler = NULL;

static GameEventPersistentCounter s_counters[EVENT_MAX_PERSISTENT_COUNTERS];
static uint8_t s_counter_count = 0;

/* ========================================================================= */
/* DEFINICIONES ESTÁTICAS DE REGLAS POR DEFECTO                              */
/* ========================================================================= */

static const GameEventRule s_default_rules[] = {
    /* Mostrar a Oziel en nivel 1, sala 3 tras reconocer el mensaje
     * de la abertura de Belmont en nivel 1, sala 4. */
    {
        .id = EVENT_RULE_L1_SHOW_OZIEL,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_OZIEL_VISIBLE,
        .condition_count = 1,
        .conditions = {
            [0] = {
                .type = EVENT_COND_FACT_OCCURRED,
                .data.fact = {
                    .fact_type = GAME_EVENT_FACT_OPENING_MESSAGE_ACK,
                    .level = 1,
                    .room = 4,
                    .entity_id = OPENING_ID_L1_R4_BELMONT}}},
        .action_count = 2,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_SET_FLAG,
                .data.flag = {
                    .flag_id = LEVEL_PROGRESS_OZIEL_VISIBLE,
                    .value = 1
                }
            },
            [1] = {
                .type = EVENT_ACTION_SET_ENTITY_VISIBILITY,
                .data.entity_visibility = {
                    .level = 1,
                    .room = 3,
                    .entity_id = ENTITY_ID_L1_R3_OZIEL,
                    .visible = 1
                }
            }
}
    },

    /* Conversaciones de Oziel */
    {
        .id = EVENT_RULE_L1_OZIEL_DIALOG_01_READ,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_OZIEL_DIALOG_01_READ,
        .condition_count = 1,
        .conditions = {[0] = {.type = EVENT_COND_FACT_OCCURRED,
                              .data.fact = {.fact_type = GAME_EVENT_FACT_CONVERSATION_ACK,
                                            .level = 1, .room = 3, .entity_id = 1}}}
    },
    {
        .id = EVENT_RULE_L1_OZIEL_DIALOG_02_READ,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_OZIEL_DIALOG_02_READ,
        .condition_count = 1,
        .conditions = {[0] = {.type = EVENT_COND_FACT_OCCURRED,
                              .data.fact = {.fact_type = GAME_EVENT_FACT_CONVERSATION_ACK,
                                            .level = 1, .room = 3, .entity_id = 2}}}
    },
    {
        .id = EVENT_RULE_L1_OZIEL_DIALOG_03_READ,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_OZIEL_DIALOG_03_READ,
        .condition_count = 1,
        .conditions = {[0] = {.type = EVENT_COND_FACT_OCCURRED,
                              .data.fact = {.fact_type = GAME_EVENT_FACT_CONVERSATION_ACK,
                                            .level = 1, .room = 3, .entity_id = 3}}}
    },
    {
        .id = EVENT_RULE_L1_OZIEL_DIALOG_04_READ,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_OZIEL_DIALOG_04_READ,
        .condition_count = 1,
        .conditions = {[0] = {.type = EVENT_COND_FACT_OCCURRED,
                              .data.fact = {.fact_type = GAME_EVENT_FACT_CONVERSATION_ACK,
                                            .level = 1, .room = 3, .entity_id = 4}}}
    },
    {
        .id = EVENT_RULE_L1_OZIEL_DIALOG_05_READ,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_OZIEL_DIALOG_05_READ,
        .condition_count = 1,
        .conditions = {[0] = {.type = EVENT_COND_FACT_OCCURRED,
                              .data.fact = {.fact_type = GAME_EVENT_FACT_CONVERSATION_ACK,
                                            .level = 1, .room = 3, .entity_id = 5}}}
    },
    /* Mostrar llave guardia de Iori despues de juntar el dinero */
    {
        .id = EVENT_RULE_L1_REVEAL_IORI_HIDEOUT_KEY,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_IORI_HIDEOUT_KEY_REVEALED,
        .condition_count = 1,
        .conditions = {
            [0] = {
                .type = EVENT_COND_FACT_OCCURRED,
                .data.fact = {
                    .fact_type = GAME_EVENT_FACT_CONVERSATION_ACK,
                    .level = 1,
                    .room = 3,
                    .entity_id = 3
                }
            }
        },
        .action_count = 2,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_SET_FLAG,
                .data.flag = {
                    .flag_id = LEVEL_PROGRESS_IORI_HIDEOUT_KEY_REVEALED,
                    .value = 1
                }
            },
            [1] = {
                .type = EVENT_ACTION_ENABLE_OBJECT,
                .data.object_state = {
                    .level = 1,
                    .room = 3,
                    .object_id = ENTITY_ID_L1_R3_IORI_HIDEOUT_KEY,
                    .active = 1
                }
            }
        }
    },
    /* Habilitar la poción en nivel 2, sala 1 tras derrotar a todos
     * los seis murciélagos configurados de la sala. */
    {
        .id = EVENT_RULE_L2_UNLOCK_POTION,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_L2_R1_POTION_UNLOCKED,
        .condition_count = 1,
        .conditions = {
            [0] = {
                .type = EVENT_COND_ALL_ENTITIES_DEFEATED,
                .data.all_defeated = {
                    .entity_count = 6,
                    .entity_ids = {
                        ENTITY_ID_L2_R1_BAT_1,
                        ENTITY_ID_L2_R1_BAT_2,
                        ENTITY_ID_L2_R1_BAT_3,
                        ENTITY_ID_L2_R1_BAT_4,
                        ENTITY_ID_L2_R1_BAT_5,
                        ENTITY_ID_L2_R1_BAT_6
                    }
                }
            }
        },
        .action_count = 2,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_SET_FLAG,
                .data.flag = {
                    .flag_id = LEVEL_PROGRESS_L2_R1_POTION_UNLOCKED,
                    .value = 1
                }
            },
            [1] = {
                .type = EVENT_ACTION_ENABLE_OBJECT,
                .data.object_state = {
                    .level = 2,
                    .room = 1,
                    .object_id = ENTITY_ID_L2_R1_POTION,
                    .active = 1
                }
            }
        }
    },
    /* Habilitar la pocion de la sala 6 al derrotar al demonio volante,
     * solamente mientras Iori siga con vida. */
    {
        .id = EVENT_RULE_L2_UNLOCK_DEMON_POTION,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_L2_R6_POTION_UNLOCKED,
        .condition_count = 2,
        .conditions = {
            [0] = {
                .type = EVENT_COND_FACT_OCCURRED,
                .data.fact = {
                    .fact_type = GAME_EVENT_FACT_ENEMY_DEFEATED,
                    .level = 2,
                    .room = 6,
                    .entity_id = ENTITY_ID_L2_R6_FLYING_DEMON
                }
            },
            [1] = {
                .type = EVENT_COND_FLAG_ACTIVE,
                .data.flag = {
                    .flag_id = LEVEL_PROGRESS_IORI_DEFEATED,
                    .expected_value = 0
                }
            }
        },
        .action_count = 1,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_ENABLE_OBJECT,
                .data.object_state = {
                    .level = 2,
                    .room = 6,
                    .object_id = ENTITY_ID_L2_R6_POTION,
                    .active = 1
                }
            }
        }
    },
    /* Regla para que las puertas de la habitacion de Iori se cierren al entrar */
    {
        .id = EVENT_RULE_L2_IORI_ROOM_ENTER,
        .execution_policy = EVENT_EXEC_REPEATABLE,
        .persistence_flag = LEVEL_PROGRESS_ID_NONE,
        .condition_count = 2,
        .conditions = {
            [0] = {
                .type = EVENT_COND_FACT_OCCURRED,
                .data.fact = {
                    .fact_type = GAME_EVENT_FACT_ROOM_ENTER,
                    .level = 2,
                    .room = 7
                }
            },
            [1] = {
                .type = EVENT_COND_FLAG_ACTIVE,
                .data.flag = {
                    .flag_id = LEVEL_PROGRESS_IORI_DEFEATED,
                    .expected_value = 0
                }
            }
        },
        .action_count = 2,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_SET_OPENING_ACTIVE,
                .data.opening_state = {
                    .level = 2,
                    .room = 7,
                    .side = GAME_EVENT_OPENING_WALL_LEFT,
                    .opening_index = 0,
                    .active = 0
                }
            },
            [1] = {
                .type = EVENT_ACTION_SET_OPENING_ACTIVE,
                .data.opening_state = {
                    .level = 2,
                    .room = 7,
                    .side = GAME_EVENT_OPENING_WALL_RIGHT,
                    .opening_index = 0,
                    .active = 0
                }
            }
        }
    },
    /* Ocultar a Oziel tras vencer a Iori */
    {
        .id = EVENT_RULE_L2_IORI_DEFEATED,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_IORI_DEFEATED,
        .condition_count = 1,
        .conditions = {
            [0] = {
                .type = EVENT_COND_FACT_OCCURRED,
                .data.fact = {
                    .fact_type = GAME_EVENT_FACT_ENEMY_DEFEATED,
                    .level = 2,
                    .room = 7,
                    .entity_id = ENTITY_ID_L2_R6_IORI
                }
            }
        },
        .action_count = 4,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_SET_OPENING_ACTIVE,
                .data.opening_state = {
                    .level = 2,
                    .room = 7,
                    .side = GAME_EVENT_OPENING_WALL_LEFT,
                    .opening_index = 0,
                    .active = 1
                }
            },
            [1] = {
                .type = EVENT_ACTION_SET_OPENING_ACTIVE,
                .data.opening_state = {
                    .level = 2,
                    .room = 7,
                    .side = GAME_EVENT_OPENING_WALL_RIGHT,
                    .opening_index = 0,
                    .active = 1
                }
            },
            [2] = {
                .type = EVENT_ACTION_SET_ENTITY_VISIBILITY,
                .data.entity_visibility = {
                    .level = 1,
                    .room = 3,
                    .entity_id = ENTITY_ID_L1_R3_OZIEL,
                    .visible = 0
                }
            },
            [3] = {
                .type = EVENT_ACTION_COMPLETE_EVENT,
                .data.chain_event = {
                    .target_event_id = EVENT_RULE_L2_IORI_DEFEATED_OBJECTS
                }
            }
        }
    },
    /* Aplicar los drops asociados al estado persistente de Iori. */
    {
        .id = EVENT_RULE_L2_IORI_DEFEATED_OBJECTS,
        .execution_policy = EVENT_EXEC_ONCE,
        .persistence_flag = LEVEL_PROGRESS_IORI_DEFEATED,
        .condition_count = 1,
        .conditions = {
            [0] = {
                .type = EVENT_COND_FACT_OCCURRED,
                .data.fact = {
                    .fact_type = GAME_EVENT_FACT_ENEMY_DEFEATED,
                    .level = 2,
                    .room = 7,
                    .entity_id = ENTITY_ID_L2_R6_IORI
                }
            }
        },
        .action_count = 2,
        .actions = {
            [0] = {
                .type = EVENT_ACTION_ENABLE_OBJECT,
                .data.object_state = {
                    .level = 2,
                    .room = 7,
                    .object_id = ENTITY_ID_L2_R7_LIFEUP,
                    .active = 1
                }
            },
            [1] = {
                .type = EVENT_ACTION_ENABLE_OBJECT,
                .data.object_state = {
                    .level = 2,
                    .room = 6,
                    .object_id = ENTITY_ID_L2_R6_POTION,
                    .active = 0
                }
            }
        }
    },
};

/* ========================================================================= */
/* ACCESO A PROGRESO Y PERSISTENCIA                                          */
/* ========================================================================= */

static uint8_t event_system_query_flag(uint16_t flag_id)
{
    if (s_progress_query_fn)
        return s_progress_query_fn(flag_id);

    if (level_manager_progress_has)
        return level_manager_progress_has(flag_id);

    return level_progress_has(&s_internal_progress, flag_id);
}

static void event_system_set_flag_value(uint16_t flag_id, uint8_t value)
{
    if (s_progress_set_fn)
    {
        s_progress_set_fn(flag_id, value);
        return;
    }

    if (level_manager_progress_set && level_manager_progress_clear)
    {
        if (value)
            level_manager_progress_set(flag_id);
        else
            level_manager_progress_clear(flag_id);
        return;
    }

    if (value)
        level_progress_set(&s_internal_progress, flag_id);
    else
        level_progress_clear(&s_internal_progress, flag_id);
}

void event_system_set_progress_handlers(GameEventProgressQueryFn query_fn, GameEventProgressSetFn set_fn)
{
    s_progress_query_fn = query_fn;
    s_progress_set_fn = set_fn;
}

void event_system_set_action_handler(GameEventActionHandler handler)
{
    s_action_handler = handler;
}

/* ========================================================================= */
/* INICIALIZACIÓN Y CICLO DE VIDA                                            */
/* ========================================================================= */

void event_system_init(void)
{
    s_listener = NULL;
    memset(&s_last_fact, 0, sizeof(s_last_fact));
    s_emit_count = 0;

    memset(s_rules, 0, sizeof(s_rules));
    memset(s_rule_states, 0, sizeof(s_rule_states));
    s_rule_count = 0;

    memset(s_defeated_entities, 0, sizeof(s_defeated_entities));
    s_defeated_count = 0;

    s_current_level = 0;
    s_current_room = 0;

    s_progress_query_fn = NULL;
    s_progress_set_fn = NULL;
    memset(&s_internal_progress, 0, sizeof(s_internal_progress));

    s_action_handler = NULL;

    memset(s_counters, 0, sizeof(s_counters));
    s_counter_count = 0;

    uint8_t default_count = 0;
    const GameEventRule *defaults = event_system_get_default_rules(&default_count);
    event_system_register_rules(defaults, default_count);
}

void event_system_set_listener(GameEventFactListener listener)
{
    s_listener = listener;
}

/* ========================================================================= */
/* REGISTRO DE DERROTAS INDIVIDUALES                                         */
/* ========================================================================= */

static uint8_t event_system_record_defeat(uint8_t level, uint8_t room, uint16_t entity_id)
{
    if (entity_id == 0)
        return 0;

    for (uint8_t i = 0; i < s_defeated_count; i++)
    {
        if (s_defeated_entities[i].entity_id == entity_id &&
            s_defeated_entities[i].level == level &&
            s_defeated_entities[i].room == room)
        {
            return 0; /* Ya registrada previamente; no duplicar */
        }
    }

    if (s_defeated_count < EVENT_MAX_TRACKED_DEFEATED_ENTITIES)
    {
        s_defeated_entities[s_defeated_count].level = level;
        s_defeated_entities[s_defeated_count].room = room;
        s_defeated_entities[s_defeated_count].entity_id = entity_id;
        s_defeated_count++;
        return 1;
    }

    return 0;
}

uint8_t event_system_is_entity_defeated(uint8_t level, uint8_t room, uint16_t entity_id)
{
    for (uint8_t i = 0; i < s_defeated_count; i++)
    {
        if (s_defeated_entities[i].entity_id == entity_id &&
            (level == 0 || s_defeated_entities[i].level == level) &&
            (room == 0 || s_defeated_entities[i].room == room))
        {
            return 1;
        }
    }
    return 0;
}

uint8_t event_system_get_defeated_count(void)
{
    return s_defeated_count;
}

void event_system_clear_room_defeats(uint8_t level, uint8_t room)
{
    uint8_t write_idx = 0;
    for (uint8_t read_idx = 0; read_idx < s_defeated_count; read_idx++)
    {
        if (s_defeated_entities[read_idx].level == level &&
            s_defeated_entities[read_idx].room == room)
        {
            continue; /* Descartar */
        }
        if (write_idx != read_idx)
        {
            s_defeated_entities[write_idx] = s_defeated_entities[read_idx];
        }
        write_idx++;
    }
    s_defeated_count = write_idx;
}

void event_system_reset_defeated_entities(void)
{
    memset(s_defeated_entities, 0, sizeof(s_defeated_entities));
    s_defeated_count = 0;
}

/* ========================================================================= */
/* EVALUACIÓN DE CONDICIONES Y ACCIONES                                      */
/* ========================================================================= */

static uint8_t event_system_eval_condition(const GameEventCondition *cond, const GameEventFact *fact)
{
    if (!cond)
        return 0;

    switch (cond->type)
    {
    case EVENT_COND_FACT_OCCURRED:
        if (fact->type != cond->data.fact.fact_type)
            return 0;
        if (cond->data.fact.level != 0 && cond->data.fact.level != fact->level)
            return 0;
        if (cond->data.fact.room != 0 && cond->data.fact.room != fact->room)
            return 0;
        if (cond->data.fact.entity_id != 0 && cond->data.fact.entity_id != fact->entity_id)
            return 0;
        return 1;

    case EVENT_COND_FLAG_ACTIVE:
    {
        uint8_t active = event_system_query_flag(cond->data.flag.flag_id);
        return active == cond->data.flag.expected_value ? 1 : 0;
    }

    case EVENT_COND_ALL_ENTITIES_DEFEATED:
    {
        for (uint8_t e = 0; e < cond->data.all_defeated.entity_count; e++)
        {
            uint16_t required_id = cond->data.all_defeated.entity_ids[e];
            uint8_t found = 0;
            for (uint8_t d = 0; d < s_defeated_count; d++)
            {
                if (s_defeated_entities[d].entity_id == required_id)
                {
                    found = 1;
                    break;
                }
            }
            if (!found)
                return 0;
        }
        return 1;
    }

    default:
        break;
    }

    return 0;
}

static void event_system_trigger_rule_by_id(uint16_t target_rule_id);

static void event_system_execute_action(const GameEventAction *action)
{
    if (!action)
        return;

    switch (action->type)
    {
    case EVENT_ACTION_SET_FLAG:
        event_system_set_flag_value(action->data.flag.flag_id, action->data.flag.value);
        break;
    case EVENT_ACTION_COMPLETE_EVENT:
        event_system_trigger_rule_by_id(action->data.chain_event.target_event_id);
        break;
    case EVENT_ACTION_SET_ENTITY_VISIBILITY:
    case EVENT_ACTION_ENABLE_OBJECT:
    case EVENT_ACTION_SET_OPENING_ACTIVE:
    default:
        break;
    }

    if (s_action_handler)
    {
        s_action_handler(action);
    }
}

static void event_system_trigger_rule_by_id(uint16_t target_rule_id)
{
    for (uint8_t i = 0; i < s_rule_count; i++)
    {
        if (s_rules[i].id == target_rule_id)
        {
            const GameEventRule *rule = &s_rules[i];
            GameEventRuleState *state = &s_rule_states[i];

            if (rule->execution_policy == EVENT_EXEC_ONCE && state->completed)
                return;

            state->execution_count++;
            if (rule->execution_policy == EVENT_EXEC_ONCE)
                state->completed = 1;

            if (rule->persistence_flag != 0)
                event_system_set_flag_value(rule->persistence_flag, 1);

            for (uint8_t a = 0; a < rule->action_count; a++)
            {
                event_system_execute_action(&rule->actions[a]);
            }
            return;
        }
    }
}

/* ========================================================================= */
/* EVALUACIÓN REACTIVA DE HECHOS                                             */
/* ========================================================================= */

uint8_t event_system_process_fact(const GameEventFact *fact)
{
    if (!fact || fact->type == GAME_EVENT_FACT_NONE)
        return 0;

    /* 1. Actualizar estado por hechos de sala */
    if (fact->type == GAME_EVENT_FACT_ROOM_ENTER)
    {
        if (fact->level != s_current_level || fact->room != s_current_room)
        {
            /* Si cambió de sala, limpiar derrotas no persistidas de la sala previa */
            if (s_current_level != 0 && s_current_room != 0)
            {
                event_system_clear_room_defeats(s_current_level, s_current_room);
            }
            s_current_level = fact->level;
            s_current_room = fact->room;
        }

        /* Sincronizar flags de persistencia para reglas ONCE */
        for (uint8_t i = 0; i < s_rule_count; i++)
        {
            if (s_rules[i].persistence_flag != 0)
            {
                if (event_system_query_flag(s_rules[i].persistence_flag))
                {
                    s_rule_states[i].completed = 1;
                }
            }
        }
    }

    /* 2. Registrar derrotas individuales para contar enemigos de forma estable */
    if (fact->type == GAME_EVENT_FACT_ENEMY_DEFEATED && fact->entity_id != 0)
    {
        event_system_record_defeat(fact->level, fact->room, fact->entity_id);
    }

    /* 3. Evaluar reglas afectadas */
    uint8_t triggered_count = 0;
    for (uint8_t i = 0; i < s_rule_count; i++)
    {
        const GameEventRule *rule = &s_rules[i];
        GameEventRuleState *state = &s_rule_states[i];

        /* Si es ejecución única y ya se completó, no volver a evaluar ni ejecutar */
        if (rule->execution_policy == EVENT_EXEC_ONCE && state->completed)
            continue;

        /* Evaluar condiciones (conjunción AND) */
        uint8_t all_met = 1;
        for (uint8_t c = 0; c < rule->condition_count; c++)
        {
            if (!event_system_eval_condition(&rule->conditions[c], fact))
            {
                all_met = 0;
                break;
            }
        }

        if (all_met && rule->condition_count > 0)
        {
            state->execution_count++;
            if (rule->execution_policy == EVENT_EXEC_ONCE)
            {
                state->completed = 1;
            }

            /* Persistir flag asociado a la regla si aplica */
            if (rule->persistence_flag != 0)
            {
                event_system_set_flag_value(rule->persistence_flag, 1);
            }

            /* Ejecutar todas las acciones configuradas */
            for (uint8_t a = 0; a < rule->action_count; a++)
            {
                event_system_execute_action(&rule->actions[a]);
            }

            triggered_count++;
        }
    }

    return triggered_count;
}

void event_system_emit(const GameEventFact *fact)
{
    if (!fact || fact->type == GAME_EVENT_FACT_NONE)
        return;

    s_last_fact = *fact;
    s_emit_count++;

    if (s_listener)
    {
        s_listener(fact);
    }

    event_system_process_fact(fact);
}

const GameEventFact *event_system_get_last_fact(void)
{
    return &s_last_fact;
}

uint32_t event_system_get_emit_count(void)
{
    return s_emit_count;
}

/* ========================================================================= */
/* CONSULTA DE ESTADO RUNTIME                                                */
/* ========================================================================= */

const GameEventRuleState *event_system_get_rule_state(uint16_t rule_id)
{
    for (uint8_t i = 0; i < s_rule_count; i++)
    {
        if (s_rules[i].id == rule_id)
            return &s_rule_states[i];
    }
    return NULL;
}

uint8_t event_system_is_rule_completed(uint16_t rule_id)
{
    const GameEventRuleState *state = event_system_get_rule_state(rule_id);
    return state ? state->completed : 0;
}

/* ========================================================================= */
/* CONTADORES PERSISTENTES VERSIONADOS                                       */
/* ========================================================================= */

uint16_t event_system_get_counter(uint16_t counter_id)
{
    if (counter_id == 0)
        return 0;

    for (uint8_t i = 0; i < s_counter_count; i++)
    {
        if (s_counters[i].counter_id == counter_id)
            return s_counters[i].value;
    }
    return 0;
}

void event_system_set_counter(uint16_t counter_id, uint16_t value)
{
    if (counter_id == 0)
        return;

    for (uint8_t i = 0; i < s_counter_count; i++)
    {
        if (s_counters[i].counter_id == counter_id)
        {
            s_counters[i].value = value;
            return;
        }
    }

    if (s_counter_count < EVENT_MAX_PERSISTENT_COUNTERS)
    {
        s_counters[s_counter_count].counter_id = counter_id;
        s_counters[s_counter_count].value = value;
        s_counter_count++;
    }
}

void event_system_increment_counter(uint16_t counter_id)
{
    uint16_t cur = event_system_get_counter(counter_id);
    event_system_set_counter(counter_id, cur + 1);
}

int event_system_export_save_data(GameEventSaveData *out_data)
{
    if (!out_data)
        return -1;

    out_data->version = EVENT_SAVE_VERSION;
    out_data->counter_count = s_counter_count;
    memset(out_data->counters, 0, sizeof(out_data->counters));
    for (uint8_t i = 0; i < s_counter_count; i++)
    {
        out_data->counters[i] = s_counters[i];
    }
    return 0;
}

int event_system_import_save_data(const GameEventSaveData *in_data)
{
    if (!in_data)
        return -1;

    if (in_data->version != EVENT_SAVE_VERSION)
    {
        printf("Error: version de guardado de contadores incompatible (%u != %u)\n",
               in_data->version, EVENT_SAVE_VERSION);
        return -2;
    }

    uint8_t count = in_data->counter_count;
    if (count > EVENT_MAX_PERSISTENT_COUNTERS)
        count = EVENT_MAX_PERSISTENT_COUNTERS;

    s_counter_count = count;
    for (uint8_t i = 0; i < count; i++)
    {
        s_counters[i] = in_data->counters[i];
    }
    return 0;
}

/* ========================================================================= */
/* CONSTRUCTORES DE HECHOS, CONDICIONES Y ACCIONES                           */
/* ========================================================================= */

GameEventFact game_event_fact_room_enter(uint8_t level, uint8_t room)
{
    GameEventFact fact;
    fact.type = GAME_EVENT_FACT_ROOM_ENTER;
    fact.level = level;
    fact.room = room;
    fact.entity_id = 0;
    fact.subtype = 0;
    fact.value = 0;
    return fact;
}

GameEventFact game_event_fact_opening_message_ack(uint8_t level, uint8_t room, uint16_t opening_id)
{
    GameEventFact fact;
    fact.type = GAME_EVENT_FACT_OPENING_MESSAGE_ACK;
    fact.level = level;
    fact.room = room;
    fact.entity_id = opening_id;
    fact.subtype = 0;
    fact.value = 0;
    return fact;
}

GameEventFact game_event_fact_conversation_ack(uint8_t level, uint8_t room, uint16_t dialog_id)
{
    GameEventFact fact;
    memset(&fact, 0, sizeof(fact));
    fact.type = GAME_EVENT_FACT_CONVERSATION_ACK;
    fact.level = level;
    fact.room = room;
    fact.entity_id = dialog_id;
    return fact;
}

GameEventFact game_event_fact_enemy_defeated(uint8_t level, uint8_t room, uint16_t enemy_id, uint8_t enemy_type)
{
    GameEventFact fact;
    fact.type = GAME_EVENT_FACT_ENEMY_DEFEATED;
    fact.level = level;
    fact.room = room;
    fact.entity_id = enemy_id;
    fact.subtype = enemy_type;
    fact.value = 0;
    return fact;
}

GameEventFact game_event_fact_item_collected(uint8_t level, uint8_t room, uint16_t item_id, uint8_t item_type, uint8_t value)
{
    GameEventFact fact;
    fact.type = GAME_EVENT_FACT_ITEM_COLLECTED;
    fact.level = level;
    fact.room = room;
    fact.entity_id = item_id;
    fact.subtype = item_type;
    fact.value = value;
    return fact;
}

GameEventCondition game_event_cond_fact(GameEventFactType fact_type, uint8_t level, uint8_t room, uint16_t entity_id)
{
    GameEventCondition cond;
    memset(&cond, 0, sizeof(cond));
    cond.type = EVENT_COND_FACT_OCCURRED;
    cond.data.fact.fact_type = fact_type;
    cond.data.fact.level = level;
    cond.data.fact.room = room;
    cond.data.fact.entity_id = entity_id;
    return cond;
}

GameEventCondition game_event_cond_flag(uint16_t flag_id, uint8_t expected_value)
{
    GameEventCondition cond;
    memset(&cond, 0, sizeof(cond));
    cond.type = EVENT_COND_FLAG_ACTIVE;
    cond.data.flag.flag_id = flag_id;
    cond.data.flag.expected_value = expected_value;
    return cond;
}

GameEventCondition game_event_cond_all_defeated(const uint16_t *entity_ids, uint8_t entity_count)
{
    GameEventCondition cond;
    memset(&cond, 0, sizeof(cond));
    cond.type = EVENT_COND_ALL_ENTITIES_DEFEATED;
    if (entity_count > EVENT_MAX_TARGET_ENTITIES)
        entity_count = EVENT_MAX_TARGET_ENTITIES;
    cond.data.all_defeated.entity_count = entity_count;
    if (entity_ids)
    {
        for (uint8_t i = 0; i < entity_count; i++)
            cond.data.all_defeated.entity_ids[i] = entity_ids[i];
    }
    return cond;
}

GameEventAction game_event_action_set_flag(uint16_t flag_id, uint8_t value)
{
    GameEventAction action;
    memset(&action, 0, sizeof(action));
    action.type = EVENT_ACTION_SET_FLAG;
    action.data.flag.flag_id = flag_id;
    action.data.flag.value = value;
    return action;
}

GameEventAction game_event_action_set_entity_visibility(uint8_t level, uint8_t room, uint16_t entity_id, uint8_t visible)
{
    GameEventAction action;
    memset(&action, 0, sizeof(action));
    action.type = EVENT_ACTION_SET_ENTITY_VISIBILITY;
    action.data.entity_visibility.level = level;
    action.data.entity_visibility.room = room;
    action.data.entity_visibility.entity_id = entity_id;
    action.data.entity_visibility.visible = visible;
    return action;
}

GameEventAction game_event_action_enable_object(uint8_t level, uint8_t room, uint16_t object_id, uint8_t active)
{
    GameEventAction action;
    memset(&action, 0, sizeof(action));
    action.type = EVENT_ACTION_ENABLE_OBJECT;
    action.data.object_state.level = level;
    action.data.object_state.room = room;
    action.data.object_state.object_id = object_id;
    action.data.object_state.active = active;
    return action;
}

GameEventAction game_event_action_set_opening_active(
    uint8_t level,
    uint8_t room,
    GameEventOpeningSide side,
    uint8_t opening_index,
    uint8_t active)
{
    GameEventAction action;
    memset(&action, 0, sizeof(action));
    action.type = EVENT_ACTION_SET_OPENING_ACTIVE;
    action.data.opening_state.level = level;
    action.data.opening_state.room = room;
    action.data.opening_state.side = side;
    action.data.opening_state.opening_index = opening_index;
    action.data.opening_state.active = active;
    return action;
}

GameEventAction game_event_action_complete_event(uint16_t target_event_id)
{
    GameEventAction action;
    memset(&action, 0, sizeof(action));
    action.type = EVENT_ACTION_COMPLETE_EVENT;
    action.data.chain_event.target_event_id = target_event_id;
    return action;
}

/* ========================================================================= */
/* VALIDACIÓN Y REGISTRO DE REGLAS                                           */
/* ========================================================================= */

int event_system_validate_rules(const GameEventRule *rules, uint8_t rule_count)
{
    if (rule_count > EVENT_MAX_RULES_TOTAL)
    {
        printf("Error validando reglas de evento: total %u excede el maximo %u\n",
               rule_count, EVENT_MAX_RULES_TOTAL);
        return -1;
    }

    if (!rules && rule_count > 0)
    {
        printf("Error validando reglas de evento: puntero nulo con cuenta %u\n", rule_count);
        return -2;
    }

    for (uint8_t i = 0; i < rule_count; i++)
    {
        const GameEventRule *rule = &rules[i];

        if (rule->id == EVENT_RULE_NONE)
        {
            printf("Error validando regla en indice %u: ID invalido 0\n", i);
            return -3;
        }

        /* Comprobar unicidad de ID */
        for (uint8_t j = i + 1; j < rule_count; j++)
        {
            if (rules[j].id == rule->id)
            {
                printf("Error validando regla ID %u: duplicado en indices %u y %u\n",
                       rule->id, i, j);
                return -4;
            }
        }

        if (rule->condition_count > EVENT_MAX_CONDITIONS_PER_RULE)
        {
            printf("Error validando regla ID %u: condiciones %u excede maximo %u\n",
                   rule->id, rule->condition_count, EVENT_MAX_CONDITIONS_PER_RULE);
            return -5;
        }

        if (rule->action_count > EVENT_MAX_ACTIONS_PER_RULE)
        {
            printf("Error validando regla ID %u: acciones %u excede maximo %u\n",
                   rule->id, rule->action_count, EVENT_MAX_ACTIONS_PER_RULE);
            return -6;
        }

        if (rule->persistence_flag > LEVEL_PROGRESS_MAX_ID)
        {
            printf("Error validando regla ID %u: flag persistente %u excede maximo %u\n",
                   rule->id, rule->persistence_flag, LEVEL_PROGRESS_MAX_ID);
            return -7;
        }

        /* Validar cada condición */
        for (uint8_t c = 0; c < rule->condition_count; c++)
        {
            const GameEventCondition *cond = &rule->conditions[c];
            switch (cond->type)
            {
            case EVENT_COND_FACT_OCCURRED:
                if (cond->data.fact.level > LEVELS_COUNT || cond->data.fact.room > LEVEL_MAX_ROOMS)
                {
                    printf("Error en regla ID %u cond %u: nivel %u o sala %u fuera de rango\n",
                           rule->id, c, cond->data.fact.level, cond->data.fact.room);
                    return -8;
                }
                break;
            case EVENT_COND_FLAG_ACTIVE:
                if (cond->data.flag.flag_id == 0 || cond->data.flag.flag_id > LEVEL_PROGRESS_MAX_ID)
                {
                    printf("Error en regla ID %u cond %u: flag_id %u fuera de rango\n",
                           rule->id, c, cond->data.flag.flag_id);
                    return -9;
                }
                break;
            case EVENT_COND_ALL_ENTITIES_DEFEATED:
                if (cond->data.all_defeated.entity_count == 0 ||
                    cond->data.all_defeated.entity_count > EVENT_MAX_TARGET_ENTITIES)
                {
                    printf("Error en regla ID %u cond %u: cantidad de entidades %u invalida\n",
                           rule->id, c, cond->data.all_defeated.entity_count);
                    return -10;
                }
                for (uint8_t e = 0; e < cond->data.all_defeated.entity_count; e++)
                {
                    if (cond->data.all_defeated.entity_ids[e] == 0)
                    {
                        printf("Error en regla ID %u cond %u: entity_id[%u] es 0\n",
                               rule->id, c, e);
                        return -11;
                    }
                }
                break;
            default:
                printf("Error en regla ID %u cond %u: tipo de condicion %u desconocido\n",
                       rule->id, c, cond->type);
                return -12;
            }
        }

        /* Validar cada acción */
        for (uint8_t a = 0; a < rule->action_count; a++)
        {
            const GameEventAction *action = &rule->actions[a];
            switch (action->type)
            {
            case EVENT_ACTION_SET_FLAG:
                if (action->data.flag.flag_id == 0 || action->data.flag.flag_id > LEVEL_PROGRESS_MAX_ID)
                {
                    printf("Error en regla ID %u accion %u: flag_id %u fuera de rango\n",
                           rule->id, a, action->data.flag.flag_id);
                    return -13;
                }
                break;
            case EVENT_ACTION_SET_ENTITY_VISIBILITY:
                if (action->data.entity_visibility.level == 0 ||
                    action->data.entity_visibility.level > LEVELS_COUNT ||
                    action->data.entity_visibility.room == 0 ||
                    action->data.entity_visibility.room > LEVEL_MAX_ROOMS ||
                    action->data.entity_visibility.entity_id == 0)
                {
                    printf("Error en regla ID %u accion %u: destino de visibilidad invalido (L:%u R:%u E:%u)\n",
                           rule->id, a,
                           action->data.entity_visibility.level,
                           action->data.entity_visibility.room,
                           action->data.entity_visibility.entity_id);
                    return -14;
                }
                break;
            case EVENT_ACTION_ENABLE_OBJECT:
                if (action->data.object_state.level == 0 ||
                    action->data.object_state.level > LEVELS_COUNT ||
                    action->data.object_state.room == 0 ||
                    action->data.object_state.room > LEVEL_MAX_ROOMS ||
                    action->data.object_state.object_id == 0)
                {
                    printf("Error en regla ID %u accion %u: destino de objeto invalido (L:%u R:%u O:%u)\n",
                           rule->id, a,
                           action->data.object_state.level,
                           action->data.object_state.room,
                           action->data.object_state.object_id);
                    return -15;
                }
                break;
            case EVENT_ACTION_SET_OPENING_ACTIVE:
                if (action->data.opening_state.level == 0 ||
                    action->data.opening_state.level > LEVELS_COUNT ||
                    action->data.opening_state.room == 0 ||
                    action->data.opening_state.room > LEVEL_MAX_ROOMS ||
                    (action->data.opening_state.side != GAME_EVENT_OPENING_WALL_LEFT &&
                    action->data.opening_state.side != GAME_EVENT_OPENING_WALL_RIGHT) ||
                    action->data.opening_state.active > 1)
                {
                    printf(
                        "Error en regla ID %u accion %u: destino de abertura invalido "
                        "(L:%u R:%u lado:%u abertura:%u activo:%u)\n",
                        rule->id,
                        a,
                        action->data.opening_state.level,
                        action->data.opening_state.room,
                        action->data.opening_state.side,
                        action->data.opening_state.opening_index,
                        action->data.opening_state.active);
                    return -18;
                }
                break;
            case EVENT_ACTION_COMPLETE_EVENT:
                if (action->data.chain_event.target_event_id == 0 ||
                    action->data.chain_event.target_event_id == rule->id)
                {
                    printf("Error en regla ID %u accion %u: encadenamiento recursivo o invalido (%u)\n",
                           rule->id, a, action->data.chain_event.target_event_id);
                    return -16;
                }
                break;
            default:
                printf("Error en regla ID %u accion %u: tipo de accion %u desconocido\n",
                       rule->id, a, action->type);
                return -17;
            }
        }
    }

    return 0;
}

int event_system_register_rules(const GameEventRule *rules, uint8_t rule_count)
{
    int validation = event_system_validate_rules(rules, rule_count);
    if (validation != 0)
        return validation;

    s_rule_count = rule_count;
    memset(s_rule_states, 0, sizeof(s_rule_states));

    if (rule_count > 0 && rules)
    {
        memcpy(s_rules, rules, rule_count * sizeof(GameEventRule));
        for (uint8_t i = 0; i < rule_count; i++)
        {
            s_rule_states[i].rule_id = s_rules[i].id;
            s_rule_states[i].completed = 0;
            s_rule_states[i].execution_count = 0;

            if (s_rules[i].persistence_flag != 0)
            {
                if (event_system_query_flag(s_rules[i].persistence_flag))
                {
                    s_rule_states[i].completed = 1;
                }
            }
        }
    }
    return 0;
}

const GameEventRule *event_system_get_rule(uint16_t rule_id)
{
    if (rule_id == EVENT_RULE_NONE)
        return NULL;

    for (uint8_t i = 0; i < s_rule_count; i++)
    {
        if (s_rules[i].id == rule_id)
            return &s_rules[i];
    }
    return NULL;
}

const GameEventRule *event_system_get_rule_by_index(uint8_t index)
{
    if (index < s_rule_count)
        return &s_rules[index];
    return NULL;
}

uint8_t event_system_get_rule_count(void)
{
    return s_rule_count;
}

const GameEventRule *event_system_get_default_rules(uint8_t *out_count)
{
    if (out_count)
        *out_count = (uint8_t)(sizeof(s_default_rules) / sizeof(s_default_rules[0]));
    return s_default_rules;
}
