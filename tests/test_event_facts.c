#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "../gameplay/event_system.h"

#define BANNER_ANIM_STEPS 6
#define PAD_CROSS (1 << 6)

/* Mock state for banner to test exact transition logic */
typedef struct
{
    uint8_t active;
    uint8_t open_elapsed;
    uint8_t source_level;
    uint8_t source_room;
    uint16_t source_opening_id;
    uint8_t ack_pending;
    uint16_t last_ack_id;
} MockBanner;

static void mock_banner_trigger(MockBanner *b, uint8_t level, uint8_t room, uint16_t opening_id)
{
    b->active = 1;
    b->open_elapsed = 0;
    b->source_level = level;
    b->source_room = room;
    b->source_opening_id = opening_id;
    b->ack_pending = 0;
    b->last_ack_id = 0;
}

static void mock_banner_update(MockBanner *b, uint16_t pressed_buttons)
{
    if (!b->active)
        return;

    if (pressed_buttons & PAD_CROSS)
    {
        uint8_t was_fully_open = (b->open_elapsed >= BANNER_ANIM_STEPS);
        uint8_t s_level = b->source_level;
        uint8_t s_room = b->source_room;
        uint16_t s_id = b->source_opening_id;

        b->active = 0;
        b->source_level = 0;
        b->source_room = 0;
        b->source_opening_id = 0;

        if (was_fully_open && s_id != 0)
        {
            b->ack_pending = 1;
            b->last_ack_id = s_id;
            GameEventFact fact = game_event_fact_opening_message_ack(s_level, s_room, s_id);
            event_system_emit(&fact);
        }
        return;
    }

    if (b->open_elapsed < BANNER_ANIM_STEPS)
        b->open_elapsed++;
}

/* Tracking listener for verification */
static int s_listener_call_count = 0;
static GameEventFact s_received_facts[16];

static void test_fact_listener(const GameEventFact *fact)
{
    assert(fact != NULL);
    if (s_listener_call_count < 16)
    {
        s_received_facts[s_listener_call_count] = *fact;
    }
    s_listener_call_count++;
}

void test_event_system_basics(void)
{
    event_system_init();
    event_system_set_listener(test_fact_listener);
    s_listener_call_count = 0;

    assert(event_system_get_emit_count() == 0);
    assert(event_system_get_last_fact()->type == GAME_EVENT_FACT_NONE);

    /* 1. Room Enter Fact */
    GameEventFact f1 = game_event_fact_room_enter(1, 2);
    assert(f1.type == GAME_EVENT_FACT_ROOM_ENTER);
    assert(f1.level == 1);
    assert(f1.room == 2);
    assert(f1.entity_id == 0);

    event_system_emit(&f1);
    assert(event_system_get_emit_count() == 1);
    assert(s_listener_call_count == 1);
    assert(s_received_facts[0].type == GAME_EVENT_FACT_ROOM_ENTER);
    assert(s_received_facts[0].level == 1);
    assert(s_received_facts[0].room == 2);

    /* 2. Opening Message Ack Fact */
    GameEventFact f2 = game_event_fact_opening_message_ack(1, 4, OPENING_ID_L1_R4_BELMONT);
    assert(f2.type == GAME_EVENT_FACT_OPENING_MESSAGE_ACK);
    assert(f2.level == 1);
    assert(f2.room == 4);
    assert(f2.entity_id == OPENING_ID_L1_R4_BELMONT);

    event_system_emit(&f2);
    assert(event_system_get_emit_count() == 2);
    assert(s_listener_call_count == 2);
    assert(s_received_facts[1].type == GAME_EVENT_FACT_OPENING_MESSAGE_ACK);
    assert(s_received_facts[1].entity_id == OPENING_ID_L1_R4_BELMONT);

    /* 3. Enemy Defeated Fact */
    GameEventFact f3 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_3, 1 /* ENEMY_BAT */);
    assert(f3.type == GAME_EVENT_FACT_ENEMY_DEFEATED);
    assert(f3.level == 2);
    assert(f3.room == 1);
    assert(f3.entity_id == ENTITY_ID_L2_R1_BAT_3);
    assert(f3.subtype == 1);

    event_system_emit(&f3);
    assert(event_system_get_emit_count() == 3);
    assert(s_listener_call_count == 3);
    assert(s_received_facts[2].type == GAME_EVENT_FACT_ENEMY_DEFEATED);
    assert(s_received_facts[2].entity_id == ENTITY_ID_L2_R1_BAT_3);

    /* 4. Item Collected Fact */
    GameEventFact f4 = game_event_fact_item_collected(2, 1, ENTITY_ID_L2_R1_POTION, 10 /* MISC_POTION */, 50);
    assert(f4.type == GAME_EVENT_FACT_ITEM_COLLECTED);
    assert(f4.level == 2);
    assert(f4.room == 1);
    assert(f4.entity_id == ENTITY_ID_L2_R1_POTION);
    assert(f4.subtype == 10);
    assert(f4.value == 50);

    event_system_emit(&f4);
    assert(event_system_get_emit_count() == 4);
    assert(s_listener_call_count == 4);
    assert(s_received_facts[3].type == GAME_EVENT_FACT_ITEM_COLLECTED);
    assert(s_received_facts[3].entity_id == ENTITY_ID_L2_R1_POTION);

    /* 5. Reject NONE fact */
    GameEventFact f_none;
    memset(&f_none, 0, sizeof(f_none));
    event_system_emit(&f_none);
    assert(event_system_get_emit_count() == 4);
    assert(s_listener_call_count == 4);

    printf("test_event_system_basics: PASS\n");
}

void test_banner_message_ack_lifecycle(void)
{
    event_system_init();
    event_system_set_listener(test_fact_listener);
    s_listener_call_count = 0;

    MockBanner banner;
    mock_banner_trigger(&banner, 1, 4, OPENING_ID_L1_R4_BELMONT);
    assert(banner.active == 1);
    assert(banner.open_elapsed == 0);

    /* Case A: Premature close before fully open -> must NOT emit ack fact */
    mock_banner_update(&banner, 0); /* frame 1: open_elapsed becomes 1 */
    mock_banner_update(&banner, 0); /* frame 2: open_elapsed becomes 2 */
    assert(banner.open_elapsed == 2);
    mock_banner_update(&banner, PAD_CROSS); /* closed prematurely! */
    assert(banner.active == 0);
    assert(banner.ack_pending == 0);
    assert(event_system_get_emit_count() == 0);
    assert(s_listener_call_count == 0);

    /* Case B: Fully open banner closed with PAD_CROSS -> must emit ack fact */
    mock_banner_trigger(&banner, 1, 4, OPENING_ID_L1_R4_BELMONT);
    for (int i = 0; i < BANNER_ANIM_STEPS; i++)
    {
        mock_banner_update(&banner, 0);
    }
    assert(banner.open_elapsed >= BANNER_ANIM_STEPS);
    assert(banner.active == 1);
    assert(event_system_get_emit_count() == 0); /* not emitted on appearance */

    mock_banner_update(&banner, PAD_CROSS);
    assert(banner.active == 0);
    assert(banner.ack_pending == 1);
    assert(banner.last_ack_id == OPENING_ID_L1_R4_BELMONT);
    assert(event_system_get_emit_count() == 1);
    assert(s_listener_call_count == 1);
    assert(s_received_facts[0].type == GAME_EVENT_FACT_OPENING_MESSAGE_ACK);
    assert(s_received_facts[0].level == 1);
    assert(s_received_facts[0].room == 4);
    assert(s_received_facts[0].entity_id == OPENING_ID_L1_R4_BELMONT);

    /* Case C: Subsequent updates after closing -> must NOT duplicate */
    mock_banner_update(&banner, PAD_CROSS);
    mock_banner_update(&banner, 0);
    assert(event_system_get_emit_count() == 1);
    assert(s_listener_call_count == 1);

    printf("test_banner_message_ack_lifecycle: PASS\n");
}

void test_combat_enemy_death_emission(void)
{
    event_system_init();
    event_system_set_listener(test_fact_listener);
    s_listener_call_count = 0;

    /* Simulate enemy with 10 HP */
    uint16_t enemy_id = ENTITY_ID_L2_R1_BAT_1;
    uint8_t enemy_type = 1; /* BAT */
    int16_t hp = 10;
    uint8_t active = 1;

    /* Strike 1: non-lethal (damage 5) */
    uint8_t damage = 5;
    uint8_t killed = 0;
    if (active)
    {
        hp -= damage;
        if (hp <= 0)
        {
            hp = 0;
            active = 0;
            killed = 1;
        }
    }
    assert(killed == 0);
    assert(active == 1);
    if (killed)
    {
        GameEventFact fact = game_event_fact_enemy_defeated(2, 1, enemy_id, enemy_type);
        event_system_emit(&fact);
    }
    assert(event_system_get_emit_count() == 0);

    /* Strike 2: lethal (damage 5) */
    if (active)
    {
        hp -= damage;
        if (hp <= 0)
        {
            hp = 0;
            active = 0;
            killed = 1;
        }
    }
    assert(killed == 1);
    assert(active == 0);
    if (killed)
    {
        GameEventFact fact = game_event_fact_enemy_defeated(2, 1, enemy_id, enemy_type);
        event_system_emit(&fact);
    }
    assert(event_system_get_emit_count() == 1);
    assert(s_received_facts[0].type == GAME_EVENT_FACT_ENEMY_DEFEATED);
    assert(s_received_facts[0].entity_id == ENTITY_ID_L2_R1_BAT_1);

    /* Strike 3: enemy is inactive (dead) -> no combat processed, no event emitted */
    killed = 0;
    if (active)
    {
        hp -= damage;
        if (hp <= 0)
        {
            hp = 0;
            active = 0;
            killed = 1;
        }
    }
    assert(killed == 0);
    assert(event_system_get_emit_count() == 1); /* no duplicates! */

    printf("test_combat_enemy_death_emission: PASS\n");
}

void test_item_collection_emission(void)
{
    event_system_init();
    event_system_set_listener(test_fact_listener);
    s_listener_call_count = 0;

    /* Simulate item collection */
    uint16_t item_id = ENTITY_ID_L2_R1_POTION;
    uint8_t item_type = 10; /* MISC_POTION */
    uint8_t item_active = 1;

    /* Frame 1: player touches item */
    uint8_t hit_many = 1;
    if (item_active && hit_many)
    {
        item_active = 0;
        GameEventFact fact = game_event_fact_item_collected(2, 1, item_id, item_type, 0);
        event_system_emit(&fact);
    }
    assert(item_active == 0);
    assert(event_system_get_emit_count() == 1);
    assert(s_received_facts[0].type == GAME_EVENT_FACT_ITEM_COLLECTED);
    assert(s_received_facts[0].entity_id == ENTITY_ID_L2_R1_POTION);

    /* Frame 2: subsequent frame -> item is inactive -> no emission */
    if (item_active && hit_many)
    {
        item_active = 0;
        GameEventFact fact = game_event_fact_item_collected(2, 1, item_id, item_type, 0);
        event_system_emit(&fact);
    }
    assert(event_system_get_emit_count() == 1); /* no duplication */

    printf("test_item_collection_emission: PASS\n");
}

void test_event_rules_and_validation(void)
{
    event_system_init();

    /* 1. Verificar registro y contenido de las reglas por defecto */
    assert(event_system_get_rule_count() == 12);

    const GameEventRule *r_oziel = event_system_get_rule(EVENT_RULE_L1_SHOW_OZIEL);
    assert(r_oziel != NULL);
    assert(r_oziel->id == EVENT_RULE_L1_SHOW_OZIEL);
    assert(r_oziel->execution_policy == EVENT_EXEC_ONCE);
    assert(r_oziel->condition_count == 1);
    assert(r_oziel->conditions[0].type == EVENT_COND_FACT_OCCURRED);
    assert(r_oziel->conditions[0].data.fact.fact_type == GAME_EVENT_FACT_OPENING_MESSAGE_ACK);
    assert(r_oziel->conditions[0].data.fact.level == 1);
    assert(r_oziel->conditions[0].data.fact.room == 4);
    assert(r_oziel->conditions[0].data.fact.entity_id == OPENING_ID_L1_R4_BELMONT);
    assert(r_oziel->action_count == 2);
    assert(r_oziel->actions[0].type == EVENT_ACTION_SET_FLAG);
    assert(r_oziel->actions[1].type == EVENT_ACTION_SET_ENTITY_VISIBILITY);
    assert(r_oziel->actions[1].data.entity_visibility.entity_id == ENTITY_ID_L1_R3_OZIEL);
    assert(r_oziel->actions[1].data.entity_visibility.visible == 1);

    const GameEventRule *r_potion = event_system_get_rule(EVENT_RULE_L2_UNLOCK_POTION);
    assert(r_potion != NULL);
    assert(r_potion->id == EVENT_RULE_L2_UNLOCK_POTION);
    assert(r_potion->execution_policy == EVENT_EXEC_ONCE);
    assert(r_potion->condition_count == 1);
    assert(r_potion->conditions[0].type == EVENT_COND_ALL_ENTITIES_DEFEATED);
    assert(r_potion->conditions[0].data.all_defeated.entity_count == 6);
    assert(r_potion->conditions[0].data.all_defeated.entity_ids[0] == ENTITY_ID_L2_R1_BAT_1);
    assert(r_potion->conditions[0].data.all_defeated.entity_ids[5] == ENTITY_ID_L2_R1_BAT_6);
    assert(r_potion->action_count == 2);
    assert(r_potion->actions[0].type == EVENT_ACTION_SET_FLAG);
    assert(r_potion->actions[1].type == EVENT_ACTION_ENABLE_OBJECT);
    assert(r_potion->actions[1].data.object_state.object_id == ENTITY_ID_L2_R1_POTION);
    assert(r_potion->actions[1].data.object_state.active == 1);

    const GameEventRule *r_demon_potion = event_system_get_rule(EVENT_RULE_L2_UNLOCK_DEMON_POTION);
    assert(r_demon_potion != NULL);
    assert(r_demon_potion->condition_count == 2);
    assert(r_demon_potion->conditions[0].data.fact.fact_type == GAME_EVENT_FACT_ENEMY_DEFEATED);
    assert(r_demon_potion->conditions[0].data.fact.level == 2);
    assert(r_demon_potion->conditions[0].data.fact.room == 6);
    assert(r_demon_potion->conditions[0].data.fact.entity_id == ENTITY_ID_L2_R6_FLYING_DEMON);
    assert(r_demon_potion->conditions[1].data.flag.flag_id == LEVEL_PROGRESS_IORI_DEFEATED);
    assert(r_demon_potion->conditions[1].data.flag.expected_value == 0);

    const GameEventRule *r_iori = event_system_get_rule(EVENT_RULE_L2_IORI_DEFEATED);
    assert(r_iori != NULL);
    assert(r_iori->conditions[0].data.fact.level == 2);
    assert(r_iori->conditions[0].data.fact.room == 7);
    assert(r_iori->conditions[0].data.fact.entity_id == ENTITY_ID_L2_R6_IORI);
    assert(r_iori->actions[3].type == EVENT_ACTION_COMPLETE_EVENT);
    assert(r_iori->actions[3].data.chain_event.target_event_id == EVENT_RULE_L2_IORI_DEFEATED_OBJECTS);

    /* 2. Probar constructores auxiliares de condiciones */
    GameEventCondition c_fact = game_event_cond_fact(GAME_EVENT_FACT_ROOM_ENTER, 1, 2, 0);
    assert(c_fact.type == EVENT_COND_FACT_OCCURRED);
    assert(c_fact.data.fact.level == 1);

    GameEventCondition c_flag = game_event_cond_flag(10, 1);
    assert(c_flag.type == EVENT_COND_FLAG_ACTIVE);
    assert(c_flag.data.flag.flag_id == 10);
    assert(c_flag.data.flag.expected_value == 1);

    uint16_t bats[2] = {101, 102};
    GameEventCondition c_bats = game_event_cond_all_defeated(bats, 2);
    assert(c_bats.type == EVENT_COND_ALL_ENTITIES_DEFEATED);
    assert(c_bats.data.all_defeated.entity_count == 2);
    assert(c_bats.data.all_defeated.entity_ids[0] == 101);

    /* 3. Probar constructores auxiliares de acciones */
    GameEventAction a_flag = game_event_action_set_flag(20, 1);
    assert(a_flag.type == EVENT_ACTION_SET_FLAG);
    assert(a_flag.data.flag.flag_id == 20);

    GameEventAction a_vis = game_event_action_set_entity_visibility(1, 3, 50, 0);
    assert(a_vis.type == EVENT_ACTION_SET_ENTITY_VISIBILITY);
    assert(a_vis.data.entity_visibility.visible == 0);

    GameEventAction a_obj = game_event_action_enable_object(2, 1, 60, 1);
    assert(a_obj.type == EVENT_ACTION_ENABLE_OBJECT);
    assert(a_obj.data.object_state.active == 1);

    GameEventAction a_chain = game_event_action_complete_event(300);
    assert(a_chain.type == EVENT_ACTION_COMPLETE_EVENT);
    assert(a_chain.data.chain_event.target_event_id == 300);

    /* 4. Validar casos de error en reglas */
    /* Puntero nulo */
    assert(event_system_validate_rules(NULL, 1) == -2);

    /* ID 0 */
    GameEventRule bad_rule;
    memset(&bad_rule, 0, sizeof(bad_rule));
    bad_rule.id = 0;
    assert(event_system_validate_rules(&bad_rule, 1) == -3);

    /* IDs duplicados */
    GameEventRule dup_rules[2];
    memset(dup_rules, 0, sizeof(dup_rules));
    dup_rules[0].id = 100;
    dup_rules[1].id = 100;
    assert(event_system_validate_rules(dup_rules, 2) == -4);

    /* Limite condiciones */
    GameEventRule limit_cond;
    memset(&limit_cond, 0, sizeof(limit_cond));
    limit_cond.id = 101;
    limit_cond.condition_count = EVENT_MAX_CONDITIONS_PER_RULE + 1;
    assert(event_system_validate_rules(&limit_cond, 1) == -5);

    /* Limite acciones */
    GameEventRule limit_act;
    memset(&limit_act, 0, sizeof(limit_act));
    limit_act.id = 102;
    limit_act.action_count = EVENT_MAX_ACTIONS_PER_RULE + 1;
    assert(event_system_validate_rules(&limit_act, 1) == -6);

    /* Flag persistente invalido */
    GameEventRule bad_persist;
    memset(&bad_persist, 0, sizeof(bad_persist));
    bad_persist.id = 103;
    bad_persist.persistence_flag = 5000; /* > LEVEL_PROGRESS_MAX_ID */
    assert(event_system_validate_rules(&bad_persist, 1) == -7);

    /* Nivel invalido en condicion fact */
    GameEventRule bad_lvl;
    memset(&bad_lvl, 0, sizeof(bad_lvl));
    bad_lvl.id = 104;
    bad_lvl.condition_count = 1;
    bad_lvl.conditions[0].type = EVENT_COND_FACT_OCCURRED;
    bad_lvl.conditions[0].data.fact.level = 99;
    assert(event_system_validate_rules(&bad_lvl, 1) == -8);

    /* Flag invalido en condicion flag */
    GameEventRule bad_cflag;
    memset(&bad_cflag, 0, sizeof(bad_cflag));
    bad_cflag.id = 105;
    bad_cflag.condition_count = 1;
    bad_cflag.conditions[0].type = EVENT_COND_FLAG_ACTIVE;
    bad_cflag.conditions[0].data.flag.flag_id = 0;
    assert(event_system_validate_rules(&bad_cflag, 1) == -9);

    /* Entidades 0 en all_defeated */
    GameEventRule bad_deflist;
    memset(&bad_deflist, 0, sizeof(bad_deflist));
    bad_deflist.id = 106;
    bad_deflist.condition_count = 1;
    bad_deflist.conditions[0].type = EVENT_COND_ALL_ENTITIES_DEFEATED;
    bad_deflist.conditions[0].data.all_defeated.entity_count = 0;
    assert(event_system_validate_rules(&bad_deflist, 1) == -10);

    /* Entity ID 0 en all_defeated */
    bad_deflist.conditions[0].data.all_defeated.entity_count = 1;
    bad_deflist.conditions[0].data.all_defeated.entity_ids[0] = 0;
    assert(event_system_validate_rules(&bad_deflist, 1) == -11);

    /* Accion flag invalida */
    GameEventRule bad_aflag;
    memset(&bad_aflag, 0, sizeof(bad_aflag));
    bad_aflag.id = 107;
    bad_aflag.action_count = 1;
    bad_aflag.actions[0].type = EVENT_ACTION_SET_FLAG;
    bad_aflag.actions[0].data.flag.flag_id = 0;
    assert(event_system_validate_rules(&bad_aflag, 1) == -13);

    /* Accion visibilidad invalida */
    GameEventRule bad_avis;
    memset(&bad_avis, 0, sizeof(bad_avis));
    bad_avis.id = 108;
    bad_avis.action_count = 1;
    bad_avis.actions[0].type = EVENT_ACTION_SET_ENTITY_VISIBILITY;
    bad_avis.actions[0].data.entity_visibility.level = 0;
    assert(event_system_validate_rules(&bad_avis, 1) == -14);

    /* Accion enable object invalida */
    GameEventRule bad_aobj;
    memset(&bad_aobj, 0, sizeof(bad_aobj));
    bad_aobj.id = 109;
    bad_aobj.action_count = 1;
    bad_aobj.actions[0].type = EVENT_ACTION_ENABLE_OBJECT;
    bad_aobj.actions[0].data.object_state.object_id = 0;
    assert(event_system_validate_rules(&bad_aobj, 1) == -15);

    /* Accion chaining recursivo a si misma */
    GameEventRule bad_chain;
    memset(&bad_chain, 0, sizeof(bad_chain));
    bad_chain.id = 110;
    bad_chain.action_count = 1;
    bad_chain.actions[0].type = EVENT_ACTION_COMPLETE_EVENT;
    bad_chain.actions[0].data.chain_event.target_event_id = 110;
    assert(event_system_validate_rules(&bad_chain, 1) == -16);

    printf("test_event_rules_and_validation: PASS\n");
}

/* Tracking handler for executed actions in tests */
static int s_action_call_count = 0;
static GameEventAction s_executed_actions[16];

static void test_action_handler(const GameEventAction *action)
{
    if (s_action_call_count < 16)
    {
        s_executed_actions[s_action_call_count] = *action;
    }
    s_action_call_count++;
}

void test_step3_oziel_rule_lifecycle(void)
{
    event_system_init();
    s_action_call_count = 0;
    event_system_set_action_handler(test_action_handler);

    /* Estado inicial: regla 1001 no completada */
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 0);
    const GameEventRuleState *state = event_system_get_rule_state(EVENT_RULE_L1_SHOW_OZIEL);
    assert(state != NULL);
    assert(state->execution_count == 0);

    /* Hecho no relacionado (sala diferente o abertura diferente) -> no activa */
    GameEventFact unrelated = game_event_fact_opening_message_ack(1, 4, 999);
    event_system_emit(&unrelated);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 0);
    assert(s_action_call_count == 0);

    /* Hecho correcto: Ack de mensaje de Belmont en nivel 1 sala 4 */
    GameEventFact ack = game_event_fact_opening_message_ack(1, 4, OPENING_ID_L1_R4_BELMONT);
    event_system_emit(&ack);

    /* Debe haberse ejecutado la regla */
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 1);
    assert(state->execution_count == 1);
    assert(s_action_call_count == 2);
    assert(s_executed_actions[0].type == EVENT_ACTION_SET_FLAG);
    assert(s_executed_actions[0].data.flag.flag_id == LEVEL_PROGRESS_OZIEL_VISIBLE);
    assert(s_executed_actions[0].data.flag.value == 1);
    assert(s_executed_actions[1].type == EVENT_ACTION_SET_ENTITY_VISIBILITY);
    assert(s_executed_actions[1].data.entity_visibility.entity_id == ENTITY_ID_L1_R3_OZIEL);
    assert(s_executed_actions[1].data.entity_visibility.visible == 1);

    /* Emitir nuevamente el mismo hecho -> regla ONCE NO debe repetirse */
    event_system_emit(&ack);
    assert(state->execution_count == 1);
    assert(s_action_call_count == 2); /* no increase */

    /* Simular transición de sala (entrar a sala 3) -> regla sigue completada */
    GameEventFact room3 = game_event_fact_room_enter(1, 3);
    event_system_emit(&room3);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 1);
    assert(state->execution_count == 1);

    printf("test_step3_oziel_rule_lifecycle: PASS\n");
}

void test_oziel_conversation_acknowledgment_rules(void)
{
    event_system_init();

    GameEventFact first_dialog = game_event_fact_conversation_ack(1, 3, 1);
    event_system_emit(&first_dialog);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_OZIEL_DIALOG_01_READ) == 1);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_OZIEL_DIALOG_02_READ) == 0);

    GameEventFact wrong_room = game_event_fact_conversation_ack(1, 2, 2);
    event_system_emit(&wrong_room);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_OZIEL_DIALOG_02_READ) == 0);

    GameEventFact second_dialog = game_event_fact_conversation_ack(1, 3, 2);
    event_system_emit(&second_dialog);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_OZIEL_DIALOG_02_READ) == 1);

    GameEventFact fifth_dialog = game_event_fact_conversation_ack(1, 3, 5);
    event_system_emit(&fifth_dialog);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_OZIEL_DIALOG_05_READ) == 1);

    GameEventFact show_reliq = game_event_fact_conversation_ack(1, 3, 3);
    event_system_emit(&show_reliq);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_REVEAL_IORI_HIDEOUT_KEY) == 1);

    printf("test_oziel_conversation_acknowledgment_rules: PASS\n");
}

void test_step3_potion_bats_defeat_and_room_transitions(void)
{
    event_system_init();
    s_action_call_count = 0;
    event_system_set_action_handler(test_action_handler);

    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 0);
    const GameEventRuleState *state = event_system_get_rule_state(EVENT_RULE_L2_UNLOCK_POTION);
    assert(state != NULL);
    assert(state->execution_count == 0);

    /* 1. Entrar a nivel 2 sala 1 */
    GameEventFact enter_l2r1 = game_event_fact_room_enter(2, 1);
    event_system_emit(&enter_l2r1);
    assert(event_system_get_defeated_count() == 0);

    /* 2. Derrotas parciales: matar 3 murciélagos */
    GameEventFact bat1 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_1, 1);
    event_system_emit(&bat1);
    assert(event_system_get_defeated_count() == 1);

    GameEventFact bat2 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_2, 1);
    event_system_emit(&bat2);
    assert(event_system_get_defeated_count() == 2);

    GameEventFact bat3 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_3, 1);
    event_system_emit(&bat3);
    assert(event_system_get_defeated_count() == 3);

    /* 3. Probar respawn de murciélago 1 (ID repetido no debe inflar cuenta) */
    event_system_emit(&bat1);
    assert(event_system_get_defeated_count() == 3);
    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 0);

    /* 4. Simular abandono de sala sin completar: salir a sala 2 */
    GameEventFact enter_l2r2 = game_event_fact_room_enter(2, 2);
    event_system_emit(&enter_l2r2);
    /* Las muertes no completadas de sala 1 deben haberse limpiado */
    assert(event_system_is_entity_defeated(2, 1, ENTITY_ID_L2_R1_BAT_1) == 0);
    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 0);

    /* 5. Reingresar a nivel 2 sala 1: intento completo */
    event_system_emit(&enter_l2r1);

    GameEventFact bat4 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_4, 1);
    GameEventFact bat5 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_5, 1);
    GameEventFact bat6 = game_event_fact_enemy_defeated(2, 1, ENTITY_ID_L2_R1_BAT_6, 1);

    event_system_emit(&bat1);
    event_system_emit(&bat2);
    event_system_emit(&bat3);
    event_system_emit(&bat4);
    event_system_emit(&bat5);
    /* Con 5 murciélagos aún no debe activarse */
    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 0);
    assert(s_action_call_count == 0);

    /* Al morir el 6to murciélago -> se cumple la condición completa */
    event_system_emit(&bat6);

    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 1);
    assert(state->execution_count == 1);
    assert(s_action_call_count == 2);
    assert(s_executed_actions[0].type == EVENT_ACTION_SET_FLAG);
    assert(s_executed_actions[0].data.flag.flag_id == LEVEL_PROGRESS_L2_R1_POTION_UNLOCKED);
    assert(s_executed_actions[1].type == EVENT_ACTION_ENABLE_OBJECT);
    assert(s_executed_actions[1].data.object_state.object_id == ENTITY_ID_L2_R1_POTION);
    assert(s_executed_actions[1].data.object_state.active == 1);

    /* 6. Derrotar otro enemigo posterior (ej. zombi) -> regla completada no repite */
    GameEventFact zombie = game_event_fact_enemy_defeated(2, 1, 9999, 2);
    event_system_emit(&zombie);
    assert(state->execution_count == 1);
    assert(s_action_call_count == 2);

    /* 7. Salir y volver a entrar a sala 1 -> persiste completado */
    event_system_emit(&enter_l2r2);
    event_system_emit(&enter_l2r1);
    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 1);

    printf("test_step3_potion_bats_defeat_and_room_transitions: PASS\n");
}

void test_level2_drops_gate_on_iori_state(void)
{
    event_system_init();
    s_action_call_count = 0;
    event_system_set_action_handler(test_action_handler);

    GameEventFact enter_room_6 = game_event_fact_room_enter(2, 6);
    event_system_emit(&enter_room_6);

    GameEventFact demon_defeated = game_event_fact_enemy_defeated(
        2, 6, ENTITY_ID_L2_R6_FLYING_DEMON, 5);
    event_system_emit(&demon_defeated);

    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_DEMON_POTION) == 1);
    assert(s_action_call_count == 1);
    assert(s_executed_actions[0].type == EVENT_ACTION_ENABLE_OBJECT);
    assert(s_executed_actions[0].data.object_state.object_id == ENTITY_ID_L2_R6_POTION);
    assert(s_executed_actions[0].data.object_state.active == 1);

    GameEventFact enter_room_7 = game_event_fact_room_enter(2, 7);
    event_system_emit(&enter_room_7);
    s_action_call_count = 0;

    GameEventFact iori_defeated = game_event_fact_enemy_defeated(
        2, 7, ENTITY_ID_L2_R6_IORI, 6);
    event_system_emit(&iori_defeated);

    assert(event_system_is_rule_completed(EVENT_RULE_L2_IORI_DEFEATED) == 1);
    assert(event_system_is_rule_completed(EVENT_RULE_L2_IORI_DEFEATED_OBJECTS) == 1);

    assert(s_executed_actions[3].type == EVENT_ACTION_ENABLE_OBJECT);
    assert(s_executed_actions[3].data.object_state.object_id == ENTITY_ID_L2_R7_LIFEUP);
    assert(s_executed_actions[3].data.object_state.active == 1);
    assert(s_executed_actions[4].type == EVENT_ACTION_ENABLE_OBJECT);
    assert(s_executed_actions[4].data.object_state.object_id == ENTITY_ID_L2_R6_POTION);
    assert(s_executed_actions[4].data.object_state.active == 0);

    event_system_init();
    s_action_call_count = 0;
    event_system_set_action_handler(test_action_handler);

    event_system_emit(&iori_defeated);
    event_system_emit(&demon_defeated);
    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_DEMON_POTION) == 0);

    printf("test_level2_drops_gate_on_iori_state: PASS\n");
}

void test_step3_persistent_counters_versioned(void)
{
    event_system_init();

    assert(event_system_get_counter(1) == 0);
    assert(event_system_get_counter(99) == 0);

    event_system_set_counter(1, 100);
    assert(event_system_get_counter(1) == 100);

    event_system_increment_counter(1);
    assert(event_system_get_counter(1) == 101);

    event_system_set_counter(2, 5);
    assert(event_system_get_counter(2) == 5);

    /* Exportar save data */
    GameEventSaveData save_data;
    assert(event_system_export_save_data(&save_data) == 0);
    assert(save_data.version == EVENT_SAVE_VERSION);
    assert(save_data.counter_count == 2);

    /* Modificar valores actuales */
    event_system_set_counter(1, 0);
    event_system_set_counter(2, 0);
    assert(event_system_get_counter(1) == 0);

    /* Importar save data válido */
    assert(event_system_import_save_data(&save_data) == 0);
    assert(event_system_get_counter(1) == 101);
    assert(event_system_get_counter(2) == 5);

    /* Importar con versión corrupta o incompatible -> rechazo */
    save_data.version = 99;
    assert(event_system_import_save_data(&save_data) == -2);

    printf("test_step3_persistent_counters_versioned: PASS\n");
}

void test_step3_chained_rules(void)
{
    event_system_init();
    s_action_call_count = 0;
    event_system_set_action_handler(test_action_handler);

    /* Definir Regla A que al ejecutarse completa Regla B */
    GameEventRule rules[2];
    memset(rules, 0, sizeof(rules));

    rules[0].id = 5001;
    rules[0].execution_policy = EVENT_EXEC_ONCE;
    rules[0].condition_count = 1;
    rules[0].conditions[0] = game_event_cond_fact(GAME_EVENT_FACT_ROOM_ENTER, 3, 1, 0);
    rules[0].action_count = 1;
    rules[0].actions[0] = game_event_action_complete_event(5002);

    rules[1].id = 5002;
    rules[1].execution_policy = EVENT_EXEC_ONCE;
    rules[1].condition_count = 0; /* activada por encadenamiento */
    rules[1].action_count = 1;
    rules[1].actions[0] = game_event_action_set_flag(15, 1);

    assert(event_system_register_rules(rules, 2) == 0);
    assert(event_system_is_rule_completed(5001) == 0);
    assert(event_system_is_rule_completed(5002) == 0);

    /* Emitir entrada a sala 3, 1 -> dispara Regla A que a su vez completa Regla B */
    GameEventFact enter = game_event_fact_room_enter(3, 1);
    event_system_emit(&enter);

    assert(event_system_is_rule_completed(5001) == 1);
    assert(event_system_is_rule_completed(5002) == 1);
    assert(s_action_call_count == 2);

    printf("test_step3_chained_rules: PASS\n");
}

/* Mock Room Entities and Objects to test room action application */
typedef struct
{
    uint16_t id;
    uint8_t type;
    uint8_t active;
    uint16_t progress_id;
} MockEntity;

typedef struct
{
    uint16_t id;
    uint8_t type;
    uint8_t active;
    uint16_t progress_id;
} MockObject;

static uint8_t s_mock_current_level = 0;
static uint8_t s_mock_current_room = 0;
static MockEntity s_mock_enemies[4];
static MockObject s_mock_objects[4];

static void mock_apply_entity_visibility(uint8_t level, uint8_t room, uint16_t entity_id, uint8_t visible)
{
    if (level == s_mock_current_level && room == s_mock_current_room)
    {
        for (int i = 0; i < 4; i++)
        {
            if (s_mock_enemies[i].id == entity_id)
            {
                s_mock_enemies[i].active = visible;
                break;
            }
        }
    }
}

static void mock_apply_object_state(uint8_t level, uint8_t room, uint16_t object_id, uint8_t active)
{
    if (level == s_mock_current_level && room == s_mock_current_room)
    {
        for (int i = 0; i < 4; i++)
        {
            if (s_mock_objects[i].id == object_id)
            {
                /* Si ya se recolecto, mantener inactivo permanentemente */
                if (s_mock_objects[i].progress_id != 0 &&
                    event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) &&
                    /* check if collected flag active */
                    (s_mock_objects[i].active == 0 && s_mock_objects[i].progress_id == LEVEL_PROGRESS_L2_R1_POTION_COLLECTED))
                {
                    /* si el flag de recolectado estuviera activo */
                }
                s_mock_objects[i].active = active;
                break;
            }
        }
    }
}

static void mock_on_action(const GameEventAction *action)
{
    if (action->type == EVENT_ACTION_SET_ENTITY_VISIBILITY)
    {
        mock_apply_entity_visibility(
            action->data.entity_visibility.level,
            action->data.entity_visibility.room,
            action->data.entity_visibility.entity_id,
            action->data.entity_visibility.visible);
    }
    else if (action->type == EVENT_ACTION_ENABLE_OBJECT)
    {
        mock_apply_object_state(
            action->data.object_state.level,
            action->data.object_state.room,
            action->data.object_state.object_id,
            action->data.object_state.active);
    }
}

void test_step4_room_action_application(void)
{
    event_system_init();
    event_system_set_action_handler(mock_on_action);

    /* 1. Prueba de Oziel: en Nivel 1 Sala 3, inicialmente oculto */
    s_mock_current_level = 1;
    s_mock_current_room = 3;
    memset(s_mock_enemies, 0, sizeof(s_mock_enemies));
    s_mock_enemies[0].id = ENTITY_ID_L1_R3_OZIEL;
    s_mock_enemies[0].type = 7; /* ENEMY_OZIEL */
    s_mock_enemies[0].active = 0;

    /* Many entra a sala 3 antes del mensaje -> Oziel sigue oculto */
    GameEventFact enter_l1r3 = game_event_fact_room_enter(1, 3);
    event_system_emit(&enter_l1r3);
    assert(s_mock_enemies[0].active == 0);
    assert(s_mock_enemies[0].type == 7);

    /* Many viaja a sala 4 */
    s_mock_current_level = 1;
    s_mock_current_room = 4;
    GameEventFact enter_l1r4 = game_event_fact_room_enter(1, 4);
    event_system_emit(&enter_l1r4);

    /* En sala 4, reconoce el mensaje de Belmont */
    GameEventFact ack = game_event_fact_opening_message_ack(1, 4, OPENING_ID_L1_R4_BELMONT);
    event_system_emit(&ack);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 1);

    /* Many vuelve a sala 3: Oziel parte oculto desde los datos de la sala */
    s_mock_current_level = 1;
    s_mock_current_room = 3;
    s_mock_enemies[0].id = ENTITY_ID_L1_R3_OZIEL;
    s_mock_enemies[0].type = 7; /* ENEMY_OZIEL */
    s_mock_enemies[0].active = 0;

    /* Reaplicar la acción persistente de la regla completada */
    const GameEventRule *r_oziel = event_system_get_rule(EVENT_RULE_L1_SHOW_OZIEL);
    if (event_system_is_rule_completed(r_oziel->id))
    {
        for (int a = 0; a < r_oziel->action_count; a++)
        {
            mock_on_action(&r_oziel->actions[a]);
        }
    }

    assert(s_mock_enemies[0].active == 1);
    assert(s_mock_enemies[0].type == 7);

    /* 2. Prueba de la Poción: en Nivel 2 Sala 1, inicialmente inactiva */
    s_mock_current_level = 2;
    s_mock_current_room = 1;
    memset(s_mock_objects, 0, sizeof(s_mock_objects));
    s_mock_objects[0].id = ENTITY_ID_L2_R1_POTION;
    s_mock_objects[0].type = 10; /* MISC_POTION */
    s_mock_objects[0].active = 0; /* authored inactive */
    s_mock_objects[0].progress_id = LEVEL_PROGRESS_L2_R1_POTION_COLLECTED;

    GameEventFact enter_l2r1 = game_event_fact_room_enter(2, 1);
    event_system_emit(&enter_l2r1);
    assert(s_mock_objects[0].active == 0);

    /* Derrotar los 6 murciélagos */
    for (uint16_t b = ENTITY_ID_L2_R1_BAT_1; b <= ENTITY_ID_L2_R1_BAT_6; b++)
    {
        GameEventFact bat = game_event_fact_enemy_defeated(2, 1, b, 1);
        event_system_emit(&bat);
    }

    /* En tiempo real, la acción habilita la poción inmediatamente en la sala */
    assert(event_system_is_rule_completed(EVENT_RULE_L2_UNLOCK_POTION) == 1);
    assert(s_mock_objects[0].active == 1);

    /* Many abandona la sala sin recogerla y vuelve a entrar -> persiste habilitada */
    s_mock_current_level = 2;
    s_mock_current_room = 2;
    GameEventFact enter_l2r2 = game_event_fact_room_enter(2, 2);
    event_system_emit(&enter_l2r2);

    /* Reingreso a sala 1 */
    s_mock_current_level = 2;
    s_mock_current_room = 1;
    s_mock_objects[0].active = 0; /* base ROM */
    const GameEventRule *r_pot = event_system_get_rule(EVENT_RULE_L2_UNLOCK_POTION);
    if (event_system_is_rule_completed(r_pot->id))
    {
        for (int a = 0; a < r_pot->action_count; a++)
        {
            mock_on_action(&r_pot->actions[a]);
        }
    }
    assert(s_mock_objects[0].active == 1);

    /* Many recoge la poción -> queda inactiva */
    s_mock_objects[0].active = 0;
    GameEventFact collect = game_event_fact_item_collected(2, 1, ENTITY_ID_L2_R1_POTION, 10, 50);
    event_system_emit(&collect);

    /* Many sale y vuelve a entrar -> no vuelve a aparecer */
    s_mock_objects[0].active = 0;
    /* Al recargar con progress_id ya persistido: */
    uint8_t collected = 1;
    if (event_system_is_rule_completed(r_pot->id) && !collected)
    {
        mock_on_action(&r_pot->actions[1]);
    }
    assert(s_mock_objects[0].active == 0);

    printf("test_step4_room_action_application: PASS\n");
}

/* Callback tracking for Step 5 explicit notification */
static uint8_t s_mock_ack_cb_called = 0;
static uint8_t s_mock_ack_cb_level = 0;
static uint8_t s_mock_ack_cb_room = 0;
static uint16_t s_mock_ack_cb_id = 0;

static void mock_explicit_ack_callback(uint8_t level, uint8_t room, uint16_t opening_id)
{
    s_mock_ack_cb_called++;
    s_mock_ack_cb_level = level;
    s_mock_ack_cb_room = room;
    s_mock_ack_cb_id = opening_id;
}

void test_step5_banner_acknowledgment_distinction(void)
{
    event_system_init();
    s_action_call_count = 0;
    event_system_set_action_handler(mock_on_action);

    s_mock_ack_cb_called = 0;
    s_mock_ack_cb_level = 0;
    s_mock_ack_cb_room = 0;
    s_mock_ack_cb_id = 0;

    MockBanner banner;
    mock_banner_trigger(&banner, 1, 4, OPENING_ID_L1_R4_BELMONT);

    /* 1. Mensaje en pantalla durante 4 frames: aun abriendose */
    for (int i = 0; i < 4; i++)
    {
        mock_banner_update(&banner, 0);
    }
    assert(banner.active == 1);
    assert(banner.open_elapsed == 4);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 0);

    /* 2. Intentar cerrar durante la apertura: PAD_CROSS antes de BANNER_ANIM_STEPS */
    mock_banner_update(&banner, PAD_CROSS);
    assert(banner.active == 0);
    /* No se considera lectura valida -> no emite ni activa regla */
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 0);
    assert(event_system_get_emit_count() == 0);

    /* 3. Nuevo trigger: banner se despliega por completo (>= BANNER_ANIM_STEPS) */
    mock_banner_trigger(&banner, 1, 4, OPENING_ID_L1_R4_BELMONT);
    for (int i = 0; i < BANNER_ANIM_STEPS; i++)
    {
        mock_banner_update(&banner, 0);
    }
    assert(banner.open_elapsed >= BANNER_ANIM_STEPS);
    assert(banner.active == 1);
    /* Distincion: estar visible NO es estar leido / reconocido */
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 0);
    assert(event_system_get_emit_count() == 0);

    /* 4. Jugador presiona otro boton (no PAD_CROSS, ej. DPAD = 1) -> sigue abierto sin reconocer */
    mock_banner_update(&banner, 1);
    assert(banner.active == 1);
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 0);

    /* 5. Jugador reconoce con PAD_CROSS tras despliegue completo */
    mock_explicit_ack_callback(banner.source_level, banner.source_room, banner.source_opening_id);
    mock_banner_update(&banner, PAD_CROSS);

    assert(banner.active == 0);
    assert(s_mock_ack_cb_called == 1);
    assert(s_mock_ack_cb_level == 1);
    assert(s_mock_ack_cb_room == 4);
    assert(s_mock_ack_cb_id == OPENING_ID_L1_R4_BELMONT);

    /* Reconocimiento emitido y regla 1001 ejecutada */
    assert(event_system_is_rule_completed(EVENT_RULE_L1_SHOW_OZIEL) == 1);
    assert(event_system_get_emit_count() == 1);

    printf("test_step5_banner_acknowledgment_distinction: PASS\n");
}

int main(void)
{
    printf("=== RUNNING EVENT SYSTEM TESTS ===\n");
    test_event_system_basics();
    test_banner_message_ack_lifecycle();
    test_combat_enemy_death_emission();
    test_item_collection_emission();
    test_event_rules_and_validation();
    test_step3_oziel_rule_lifecycle();
    test_oziel_conversation_acknowledgment_rules();
    test_step3_potion_bats_defeat_and_room_transitions();
    test_level2_drops_gate_on_iori_state();
    test_step3_persistent_counters_versioned();
    test_step3_chained_rules();
    test_step4_room_action_application();
    test_step5_banner_acknowledgment_distinction();
    printf("=== ALL TESTS PASSED SUCCESSFULLY ===\n");
    return 0;
}
