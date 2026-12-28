# Sistema de progreso y guardado

Explica cómo se guarda el estado persistente del mundo (`LevelProgress`), qué IDs existen
hoy, cómo se aplica al cargar salas, cómo se consulta desde el sistema de eventos y en qué
punto está la persistencia real (tarjeta de memoria).

> Estado actual: **el progreso vive solo en RAM**. NO hay todavía módulo de tarjeta de
> memoria ni archivo de guardado; el paso correspondiente está pendiente en
> `.agents/plans/plan-configuracion-y-guardado.md` (paso 5). "CONTINUAR" usa una posición
> fija (nivel 2, sala 1) y conserva lo que haya en memoria.

## 1. `LevelProgress`: bitset de flags

En `helpers/level/level_progress.h`:

```c
#define LEVELS_COUNT 8
#define LEVEL_MAX_ROOMS 10
#define LEVEL_PROGRESS_MAX_ID 4095
#define LEVEL_PROGRESS_FLAG_BYTES ((LEVEL_PROGRESS_MAX_ID + 8) / 8) // 512

typedef struct {
    uint8_t flags[LEVEL_PROGRESS_FLAG_BYTES]; // 512 bytes
} LevelProgress;
```

Operaciones inline, con validación de rango (ID 0 e IDs > 4095 se ignoran):

- `level_progress_has(prog, id)` → 1/0
- `level_progress_set(prog, id)`
- `level_progress_clear(prog, id)`

Bit: `flags[id >> 3]` bit `id & 7`.

### IDs definidos (`LevelProgressId`)

| ID | Nombre | Uso |
|---:|---|---|
| 0 | `LEVEL_PROGRESS_ID_NONE` | Sin progreso. |
| 1 | `LEVEL_PROGRESS_IORI_HIDEOUT_KEY` | Llave de la guarida (reliquia en L1 R3). |
| 2 | `LEVEL_PROGRESS_IORI_HIDEOUT_DOOR` | Abertura de piso en L1 R2 (guarida). |
| 3 | `LEVEL_PROGRESS_IORI_DEFEATED` | Iori derrotado (enemigo en L2 R6). |
| 4 | `LEVEL_PROGRESS_VAMPIRE_KILLER` | Reliquia Vampire Killer (L2 R7); requisito de abertura L1 R4. |
| 5 | `LEVEL_PROGRESS_L2_R4_LIFEUP_COLLECTED` | Life Up en L2 R4. |
| 6 | `LEVEL_PROGRESS_OZIEL_HIDDEN` | Flag definido (sin uso directo en reglas actuales). |
| 7 | `LEVEL_PROGRESS_L2_R1_POTION_UNLOCKED` | Poción de L2 R1 habilitada. |
| 8 | `LEVEL_PROGRESS_L2_R1_POTION_COLLECTED` | Poción de L2 R1 recogida. |
| 9 | `LEVEL_PROGRESS_OZIEL_VISIBLE` | Oziel visible (regla L1). |
| 10–14 | `LEVEL_PROGRESS_OZIEL_DIALOG_01_READ` … `_05_READ` | Diálogos de Oziel reconocidos. |
| 15 | `LEVEL_PROGRESS_IORI_HIDEOUT_KEY_REVEALED` | Llave revelada tras el diálogo 3 de Oziel. |
| 16 | `LEVEL_PROGRESS_L2_R6_LEFT_OPENING_STATE` | Estado de abertura izquierda L2 R6. |
| 17 | `LEVEL_PROGRESS_L2_R6_RIGHT_OPENING_STATE` | Estado de abertura derecha L2 R6. |
| 18 | `LEVEL_PROGRESS_L2_R6_POTION_UNLOCKED` | Poción de L2 R6 revelada. |
| 19 | `LEVEL_PROGRESS_L2_R6_POTION_COLLECTED` | Poción de L2 R6 recogida. |
| 20 | `LEVEL_PROGRESS_L2_R7_LIFEUP_COLLECTED` | Life up de L2 R7 recogido. |
| 21 | `LEVEL_PROGRESS_DOUBLE_JUMP` | Habilidad de doble salto. |
| 22 | `LEVEL_PROGRESS_HIGH_JUMP` | Habilidad de salto alto. |
| 23 | `LEVEL_PROGRESS_L1_R4_BELMONT_DOOR_OPEN` | Estado abierto de la salida Belmont en L1 R4. |

Los IDs 24..4095 están libres para futuros elementos.

## 2. Dueño y API: `level_manager`

En `helpers/level/level_manager.c`, el bitset vive en:

```c
static LevelProgress s_level_progress;
```

API pública (`level_manager.h`):

| Función | Efecto |
|---|---|
| `level_manager_set_progress_state(const LevelProgress *p)` | Copia `p` al estado activo. |
| `level_manager_get_progress_state(LevelProgress *p)` | Copia el estado activo a `p`. |
| `level_manager_progress_has(uint16_t id)` | Consulta un flag. |
| `level_manager_progress_set(uint16_t id)` | Activa un flag. |
| `level_manager_progress_clear(uint16_t id)` | Limpia un flag. |

El estado comienza a ceros (BSS). `main.c::reset_progress()` aplica explícitamente un
`LevelProgress{0}` al iniciar una partida nueva.

## 3. Cómo se escribe el progreso

Cada elemento persistente tiene un `progress_id` en los datos del nivel y el sistema que
lo "consume" activa el flag:

| Elemento | Dónde se activa el flag |
|---|---|
| Reliquia recogida | `level_manager_render_entities()` al detectar toque con Many: `level_manager_progress_set(misc->progress_id)`. |
| Objeto misc recogido (poción, life up, …) | Igual, en la rama `hit_many`: si `progress_id != 0`, lo activa. |
| Enemigo único derrotado | Al confirmar muerte (`enemy_take_damage` devuelve `killed`): si `progress_id != 0`, lo activa. |
| Abertura cambiada de estado | `level_manager_set_opening_active()`: activa el flag si el estado difiere del base; lo limpia si vuelve al base. |
| Regla de evento completada | El sistema de eventos escribe su `persistence_flag` (ver [mecanismo-de-eventos.md](mecanismo-de-eventos.md)). |

## 4. Cómo se lee y aplica al cargar una sala

En `level_manager_load_room()`:

1. **Aberturas**: `level_manager_apply_opening_progress()` invierte `active` de cada abertura
   cuyo `progress_id` esté activo (el flag significa "difiero del estado base").
2. **Objetos**: si `level_manager_progress_has(misc->progress_id)`, `misc->active = 0`.
   Las reliquias con flag activo no reaparecen; los objetos temporales que tenían flag
   (poción, life up) tampoco.
3. **Enemigos**: si `level_manager_progress_has(enemy->progress_id)`, se eliminan
   (`type = ENEMY_NONE`, `active = 0`). Esto aplica a enemigos con `progress_id` (p. ej.
   Iori, `LEVEL_PROGRESS_IORI_DEFEATED`).
4. **Acciones de eventos**: `level_manager_apply_room_event_actions(level, room)` recorre
   las reglas de evento; para cada regla completada (o cuyo `persistence_flag` esté en
   progreso) y dirigida a esta sala, aplica:
   - `EVENT_ACTION_SET_ENTITY_VISIBILITY` → `level_manager_apply_entity_visibility(...)`
     (busca el enemigo por `id` y pone `active = visible`).
   - `EVENT_ACTION_ENABLE_OBJECT` → `level_manager_apply_object_state(...)` (busca el
     objeto por `id`; si su `progress_id` ya está en progreso, lo mantiene inactivo;
     si no, pone `active`).

Resultado: al abandonar y volver a una sala, o al cargar progreso antes de construir una
sala, los cambios persistentes se reconstruyen a partir de la configuración base + bitset,
sin mutar nunca los datos `const`.

## 5. Qué es temporal y qué es persistente

- **Temporal (se reinicia al entrar a la sala)**:
  - Enemigos comunes sin `progress_id` (incluidos los zombies, que además tienen respawn
    dinámico durante la estancia).
  - Velas y objetos temporales (`type >= MISC_CANDLE`) sin `progress_id`: se restauran a su
    estado inicial (`initial_type`, `initial_y`, colores) y reaparecen.
  - Dinero (`MISC_CASH`) devuelto por una vela: vuelve a ser vela al recargar.
- **Persistente (se conserva)**:
  - Reliquias (todas las `RELIC_*` deben tener `progress_id`; si no, `level_manager_load_room`
    muestra error y falla).
  - Objetos marcados con `progress_id` (poción L2 R1, life up L2 R5).
  - Enemigos con `progress_id` (Iori).
  - Aberturas con `progress_id`.
  - Flags de reglas de eventos.
- **Otros elementos de estado del jugador**: nivel, exp, hp/mp, atributos, dinero y reliquias
  viven en el singleton global `many` (`gameplay/many.c`). `many_reset_new_game()` reinicia
  todo (partida nueva); `many_reset_spawn()` solo reinicia el estado transitorio.

## 6. Relación con "CONTINUAR" y partida nueva

- **Partida nueva** (`main.c::reset_progress`):
  - `LevelProgress progress = {0}` → `level_manager_set_progress_state(&progress)`.
  - `many_reset_new_game()`: HP 70, MP 0, nivel 1, ATT 1, dinero 0, exp 0, reliquias a
    cero, posición inicial.
  - `currentLevel = 1`, `currentRoom = 1`.
- **Continuar** (`main.c::continue_progress`):
  - Conserva nivel, experiencia, atributos y reliquias del singleton `many`.
  - `many_reset_spawn()` limpia estado transitorio (velocidades, timers, estado IDLE,
    i-frames, muerte).
  - Restaura `hp = max_hp`, `mp = max_mp`.
  - Fija `currentLevel = 2`, `currentRoom = 1` como posición temporal [todo].
  - **No** recarga `LevelProgress`: el progreso en RAM es el de la sesión actual.

El sistema de eventos también mantiene estado runtime no persistido en `LevelProgress`:
lista de derrotas individuales por sala (`s_defeated_entities`, 32 max) que se limpia al
cambiar de sala, y contadores persistentes versionados (`GameEventSaveData`) con
`event_system_export_save_data` / `event_system_import_save_data` preparados para el futuro
guardado.

## 7. Piezas preparadas para el guardado futuro

- `LevelProgress` (512 bytes) es serializable tal cual: sin punteros.
- El plan define el guardado en tarjeta de memoria (no implementado):
  verificar la API de memcard de PSn00bSDK, formato versionado con posición/checkpoint,
  progreso del jugador y `LevelProgress`, validar al cargar y manejar errores/ausencia de
  tarjeta.
- `GameEventSaveData` (versión 1) para contadores persistentes.
- `level_manager_get_progress_state()` / `level_manager_set_progress_state()` son los puntos
  de inyección/extracción del bitset para el futuro módulo de guardado.
