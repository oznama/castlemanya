# Mecanismo de eventos

Sistema declarativo de reglas que combinan **hechos** (fact), **condiciones** y **acciones**
sin lógica especial por caso. Vive en `gameplay/event_system.c` / `event_system.h`.

## 1. Conceptos

- **Hecho (`GameEventFact`)**: algo que ocurrió, emitido por un sistema del juego.
- **Regla (`GameEventRule`)**: condiciones (AND) + acciones + política de ejecución
  (`ONCE` o `REPEATABLE`) + flag de persistencia opcional.
- **Estado runtime (`GameEventRuleState`)**: `completed` y `execution_count` por regla.
- **Acciones**: pueden modificar flags de progreso, visibilidad de entidades, estado de
  objetos, aberturas, o encadenar otra regla.
- **Registro de derrotas**: lista de derrotas individuales por `(level, room, entity_id)`
  para contar enemigos sin depender de respawns.

Límites (`event_system.h`):

```c
#define EVENT_MAX_CONDITIONS_PER_RULE 4
#define EVENT_MAX_ACTIONS_PER_RULE 4
#define EVENT_MAX_TARGET_ENTITIES 8
#define EVENT_MAX_RULES_TOTAL 32
#define EVENT_MAX_TRACKED_DEFEATED_ENTITIES 32
#define EVENT_MAX_PERSISTENT_COUNTERS 8
#define EVENT_SAVE_VERSION 1
```

## 2. Hechos

### Tipos (`GameEventFactType`)

| Tipo | Origen | Cuándo se emite |
|---|---|---|
| `GAME_EVENT_FACT_ROOM_ENTER` | `ui/gameplay.c` | Tras completar la carga/spawn/fade de una sala (`game_event_fact_room_enter`). |
| `GAME_EVENT_FACT_OPENING_MESSAGE_ACK` | `ui/event_banner.c` | Al cerrar con CRUZ un banner de mensaje de abertura que ya estaba completamente abierto (`game_event_fact_opening_message_ack`). |
| `GAME_EVENT_FACT_CONVERSATION_ACK` | `gameplay/npc.c` | Al terminar una conversación con Oziel (`game_event_fact_conversation_ack(1, 3, dialog_id)`). |
| `GAME_EVENT_FACT_ENEMY_DEFEATED` | `helpers/level/level_manager.c` | Cuando `enemy_take_damage` confirma la muerte (`game_event_fact_enemy_defeated`). |
| `GAME_EVENT_FACT_ITEM_COLLECTED` | `helpers/level/level_manager.c` | Al recoger reliquia u objeto misc (`game_event_fact_item_collected`). |

### Estructura

```c
typedef struct {
    GameEventFactType type;
    uint8_t level, room;
    uint16_t entity_id; // abertura, enemigo u objeto
    uint8_t subtype;    // EnemyType o MISC_TYPE
    uint8_t value;      // valor adicional (p. ej. oro)
} GameEventFact;
```

Constructores en `event_system.c` rellenan el hecho con el origen correspondiente.

### Emisión

`event_system_emit(fact)`:

1. Guarda `s_last_fact` y aumenta `s_emit_count`.
2. Si hay listener registrado (`event_system_set_listener`), lo llama.
3. Llama a `event_system_process_fact(fact)` (evaluación reactiva).

## 3. Condiciones

```c
typedef enum {
    EVENT_COND_NONE = 0,
    EVENT_COND_FACT_OCCURRED,        // el hecho actual coincide con un filtro
    EVENT_COND_FLAG_ACTIVE,          // flag de progreso con valor esperado
    EVENT_COND_ALL_ENTITIES_DEFEATED // todos los IDs de la lista registrados como derrotados
} GameEventConditionType;
```

- `EVENT_COND_FACT_OCCURRED` (`GameEventFactFilter`): `fact_type`, `level` (0 = cualquiera),
  `room` (0 = cualquiera), `entity_id` (0 = cualquiera).
- `EVENT_COND_FLAG_ACTIVE` (`GameEventFlagCondition`): `flag_id`, `expected_value`.
- `EVENT_COND_ALL_ENTITIES_DEFEATED` (`GameEventAllDefeatedCondition`): `entity_count`
  (1..8) y `entity_ids[]`. Se evalúa contra `s_defeated_entities`.

**Lógica**: todas las condiciones de la regla se combinan con AND. Para un OR se definen
reglas independientes (forma normal disyuntiva).

## 4. Acciones

```c
typedef enum {
    EVENT_ACTION_NONE = 0,
    EVENT_ACTION_SET_FLAG,             // flag_id, value
    EVENT_ACTION_SET_ENTITY_VISIBILITY,// level, room, entity_id, visible
    EVENT_ACTION_ENABLE_OBJECT,        // level, room, object_id, active
    EVENT_ACTION_COMPLETE_EVENT,       // target_event_id (encadena otra regla)
    EVENT_ACTION_SET_OPENING_ACTIVE    // level, room, side, opening_index, active
} GameEventActionType;
```

`EVENT_ACTION_SET_OPENING_ACTIVE` solo admite lados `GAME_EVENT_OPENING_WALL_LEFT` y
`GAME_EVENT_OPENING_WALL_RIGHT`.

Constructores: `game_event_action_set_flag`, `_set_entity_visibility`,
`_enable_object`, `_set_opening_active`, `_complete_event`.

## 5. Regla

```c
typedef struct {
    uint16_t id;                               // único, != 0
    GameEventExecutionPolicy execution_policy; // ONCE o REPEATABLE
    uint16_t persistence_flag;                 // LevelProgressId si ONCE
    uint8_t condition_count;
    GameEventCondition conditions[4];
    uint8_t action_count;
    GameEventAction actions[4];
} GameEventRule;
```

- `EVENT_EXEC_ONCE`: tras ejecutarse queda `completed = 1` y no se vuelve a evaluar; si su
  `persistence_flag` está en progreso al registrar/sincronizar, se marca completada sin
  ejecutarse.
- `EVENT_EXEC_REPEATABLE`: se evalúa siempre y ejecuta cada vez que se cumple.

## 6. Evaluación: `event_system_process_fact()`

1. Si el hecho es `ROOM_ENTER`:
   - Si cambió `(level, room)` respecto a `s_current_level/room`, limpia derrotas de la sala
     anterior (`event_system_clear_room_defeats`).
   - **Sincroniza** reglas ONCE: para cada regla con `persistence_flag`, si el flag está en
     progreso, la marca `completed = 1`.
2. Si el hecho es `ENEMY_DEFEATED` con `entity_id != 0`: registra la derrota individual
   (`event_system_record_defeat`, sin duplicados; máx. 32).
3. Recorre todas las reglas:
   - Salta reglas ONCE ya completadas.
   - Evalúa todas las condiciones contra el hecho actual (AND).
   - Si se cumplen (y hay al menos una condición):
     - `execution_count++`; si es ONCE, `completed = 1`.
     - Si `persistence_flag != 0`, lo activa en progreso.
     - Ejecuta cada acción.
     - Incrementa el número de reglas disparadas que devuelve la función.

### Ejecución de una acción (`event_system_execute_action`)

- `SET_FLAG` → `event_system_set_flag_value(flag_id, value)` (usa el manejador inyectado, o
  funciones débiles `level_manager_progress_*`, o un `LevelProgress` interno).
- `COMPLETE_EVENT` → `event_system_trigger_rule_by_id(target_id)`: busca la regla,
  respeta ONCE, marca estado, activa su `persistence_flag` y ejecuta sus acciones.
- Las acciones de **mundo** (`SET_ENTITY_VISIBILITY`, `ENABLE_OBJECT`,
  `SET_OPENING_ACTIVE`) no se aplican aquí: el evaluador simplemente las pasa al
  **manejador de acciones** registrado (`event_system_set_action_handler`).

### Manejador de acciones del juego: `ui/gameplay.c::on_event_system_action`

| Acción | Llamada |
|---|---|
| `SET_ENTITY_VISIBILITY` | `level_manager_apply_entity_visibility(level, room, entity_id, visible)` |
| `ENABLE_OBJECT` | `level_manager_apply_object_state(level, room, object_id, active)` |
| `SET_OPENING_ACTIVE` | Conviene `side` a `LevelBorderSide` y llama `level_manager_request_opening_state(level, room, side, index, active)` |

`request_opening_state` solo actúa sobre la sala actual y encola la petición para que se
anime en el bucle de gameplay (ver [aberturas-y-transiciones.md](aberturas-y-transiciones.md)).
Si la acción apunta a otra
sala, la aplicación se hace al cargarla vía `level_manager_apply_room_event_actions`.

## 7. Aplicación al cargar una sala

`level_manager_apply_room_event_actions(currentLevel, currentRoom)` (llamada al final de
`level_manager_load_room`):

- Recorre todas las reglas.
- Considera "completada" si `event_system_is_rule_completed(rule->id)` **o** si
  `rule->persistence_flag` está en progreso.
- Para cada acción `SET_ENTITY_VISIBILITY` o `ENABLE_OBJECT` dirigida a la sala actual,
  aplica el estado (por `id` estable). `SET_OPENING_ACTIVE` se ignora aquí (las aberturas se
  reconstruyen con `apply_opening_progress`).

Esto hace que las acciones de reglas completadas en otras salas (o en sesiones previas con
el flag persistido) se reconstruyeran al entrar.

## 8. Reglas por defecto (`s_default_rules`)

Se registran en `event_system_init()` (llamada desde `gameplay_main()` al iniciar).

| Regla | ID | Política | Condición | Acciones |
|---|---:|---|---|---|
| `EVENT_RULE_L1_SHOW_OZIEL` | 1001 | ONCE, flag `OZIEL_VISIBLE` | Hecho `OPENING_MESSAGE_ACK` L1 R4 `OPENING_ID_L1_R4_BELMONT` | Set flag `OZIEL_VISIBLE`; visibilidad de `ENTITY_ID_L1_R3_OZIEL` = 1 (L1 R3). |
| `EVENT_RULE_L1_OZIEL_DIALOG_01..05_READ` | 1002..1006 | ONCE, flag `OZIEL_DIALOG_0N_READ` | Hecho `CONVERSATION_ACK` L1 R3 `entity_id = N` (ID de diálogo 1..5) | (Sin acciones explícitas; el flag lo escribe la regla.) |
| `EVENT_RULE_L1_REVEAL_IORI_HIDEOUT_KEY` | 1007 | ONCE, flag `IORI_HIDEOUT_KEY_REVEALED` | Hecho `CONVERSATION_ACK` L1 R3 `entity_id = 3` (diálogo 3 de Oziel) | Set flag; habilitar objeto `ENTITY_ID_L1_R3_IORI_HIDEOUT_KEY` (L1 R3). |
| `EVENT_RULE_L2_UNLOCK_POTION` | 2001 | ONCE, flag `L2_R1_POTION_UNLOCKED` | `ALL_ENTITIES_DEFEATED` de 6 IDs `BAT_1..BAT_6` | Set flag; habilitar objeto `ENTITY_ID_L2_R1_POTION` (L2 R1). |
| `EVENT_RULE_L2_IORI_ROOM_ENTER` | 2003 | REPEATABLE | `ROOM_ENTER` L2 R7 **y** flag `IORI_DEFEATED` = 0 | Cerrar abertura izquierda y derecha (índice 0) de L2 R7. |
| `EVENT_RULE_L2_IORI_DEFEATED` | 2002 | ONCE, flag `IORI_DEFEATED` | Hecho `ENEMY_DEFEATED` L2 R7 `ENTITY_ID_L2_R6_IORI` | Abrir aberturas izquierda/derecha de L2 R7; ocultar `ENTITY_ID_L1_R3_OZIEL`; completar la regla de drops. |
| `EVENT_RULE_L2_UNLOCK_DEMON_POTION` | 2004 | ONCE, flag `L2_R6_POTION_UNLOCKED` | Derrota del demonio volador en L2 R6 **y** `IORI_DEFEATED` = 0 | Habilitar la poción en L2 R6. |
| `EVENT_RULE_L2_IORI_DEFEATED_OBJECTS` | 2005 | ONCE, flag `IORI_DEFEATED` | Derrota de Iori en L2 R7 | Habilitar el life up de L2 R7 y ocultar la poción de L2 R6. |

Observaciones:

- Las reglas de diálogos de Oziel no tienen acciones; su efecto visible es el flag
  `DIALOG_0N_READ` que consulta `npc_find_interactable` para elegir el siguiente diálogo.
- La regla de entrada a la sala de Iori (`REPEATABLE`, flag de persistencia 0) se evalúa
  en cada `ROOM_ENTER` de L2 R7: solo se dispara mientras Iori no esté derrotado.
- Los IDs de entidad y regla son estables y únicos (codificados por nivel/sala, p. ej.
  `1031` = L1 R3 Oziel; `2011..2016` = murciélagos L2 R1).

## 9. Validación

`event_system_validate_rules(rules, count)` comprueba antes de registrar:

- `count <= EVENT_MAX_RULES_TOTAL`, puntero no nulo.
- `id != 0` y sin duplicados.
- `condition_count/action_count` dentro de límites; `persistence_flag <= 4095`.
- Condiciones: niveles `<= LEVELS_COUNT`, salas `<= LEVEL_MAX_ROOMS`; flags en rango 1..4095;
  `ALL_ENTITIES_DEFEATED` con 1..8 IDs no nulos.
- Acciones: `SET_FLAG` con flag en rango; visibilidad/objeto con nivel 1..8, sala 1..10 e ID
  distinto de 0; abertura con lado izquierdo/derecho y `active <= 1`; `COMPLETE_EVENT` sin
  encadenarse a sí mismo ni a ID 0.

Cada error devuelve un código negativo distinto e imprime el motivo. `event_system_register_rules`
copia las reglas al array estático y sincroniza `completed` con el progreso actual.

## 10. Listener de hechos y estado auxiliar

- `event_system_set_listener(fn)`: callback opcional recibido en cada emisión (útil para
  depuración/tests).
- `event_system_get_last_fact()`, `event_system_get_emit_count()`.
- Derrotas: `event_system_is_entity_defeated(level, room, entity_id)`,
  `event_system_get_defeated_count()`, `event_system_clear_room_defeats(level, room)`,
  `event_system_reset_defeated_entities()`.
- Contadores persistentes: `event_system_get_counter`, `event_system_set_counter`,
  `event_system_increment_counter` (máx. 8); exportación/importación versionada con
  `GameEventSaveData` (`EVENT_SAVE_VERSION = 1`).

## 11. Resultado de los ejemplos del plan

- **Oziel oculto tras reconocer el mensaje de una abertura**: regla `L1_SHOW_OZIEL` sobre
  `OPENING_MESSAGE_ACK`. El hecho solo se emite si el banner se cerró cuando ya estaba
  completamente abierto (`open_elapsed >= BANNER_ANIM_STEPS`), es decir tras mostrarse.
- **Poción tras derrotar a los seis murciélagos**: regla `L2_UNLOCK_POTION` con
  `ALL_ENTITIES_DEFEATED` sobre los IDs `L2_R1_BAT_1..6`. Solo cuentan los seis IDs
  configurados, no un contador de muertes (los respawns no afectan).
