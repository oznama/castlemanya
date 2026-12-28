# Aberturas de borde, transiciones entre salas y aperturas dinámicas

Documenta cómo una sala se conecta con otras mediante huecos en sus bordes: la
configuración (`BorderOpening`), la detección de transición, las zonas de activación con
mensaje y requisitos, la animación de apertura/cierre y la regeneración de geometría.

## 1. Estructura de borde: `LevelSkipBorder`

En `helpers/level/level_generator.h`:

```c
typedef struct {
    uint8_t skip_floor, skip_ceiling, skip_wall_left, skip_wall_rigth;

    BorderOpening floor_openings[LEVEL_MAX_OPENINGS];     uint8_t floor_openings_count;
    BorderOpening ceiling_openings[LEVEL_MAX_OPENINGS];   uint8_t ceiling_openings_count;
    BorderOpening wall_left_openings[LEVEL_MAX_OPENINGS]; uint8_t wall_left_openings_count;
    BorderOpening wall_right_openings[LEVEL_MAX_OPENINGS];uint8_t wall_right_openings_count;
} LevelSkipBorder;
```

Alias: `typedef LevelSkipBorder LevelBorderConfig;`. Hasta `LEVEL_MAX_OPENINGS = 4` aberturas
por borde. Los lados se referencian con `LevelBorderSide` (definido en `level_manager.h`):
`FLOOR`, `CEILING`, `WALL_LEFT`, `WALL_RIGHT`.

### `BorderOpening`

```c
typedef struct {
    uint16_t id;            // ID estable único de la abertura
    uint16_t start;         // tile inicial del hueco en el eje correspondiente
    uint16_t size;          // tamaño del hueco en tiles
    uint8_t active;         // 1 habilitada, 0 no
    uint8_t target_room;    // 0 = automático, >0 = sala específica
    uint8_t target_level;   // 0 = mismo nivel, >0 = nivel específico
    int16_t target_x;       // coordenada X destino (-1 = automática)
    int16_t target_y;       // coordenada Y destino (-1 = automática)
    uint16_t progress_id;   // flag que guarda el estado (invertido) de la abertura

    uint8_t activation_enabled;      // 1 si tiene zona de activación
    uint16_t activation_x, activation_y;          // centro de la zona (px mundo)
    uint16_t activation_half_width, activation_half_height;
    uint16_t required_progress_id;   // requisito; 0 = sin requisito
    const char *activation_message;  // texto opcional; NULL = sin mensaje
} BorderOpening;
```

- `start`/`size` se miden en tiles del eje perpendicular al borde: en piso/techo sobre X
  (columnas), en paredes sobre Y (filas).
- El hueco físico en la geometría depende del espesor del borde: piso 3 tiles, techo 1,
  paredes 2 (ver `level_manager_opening_thickness`).

## 2. Huecos en la geometría

`level_build_border()` (al generar la sala con `level_generate_base`) omite los tiles que
caen dentro de aberturas **activas** (`level_border_find_opening_at`), y también omite el
borde completo si `skip_*` está activo:

- `skip_wall_left`, `skip_wall_rigth`, `skip_ceiling`, `skip_floor`.

Consecuencia: una abertura `active = 1` es un agujero real por el que Many puede salir de la
sala; una abertura `active = 0` está "tapada" por la geometría del borde (aunque puede
tener una zona de activación que la abra).

## 3. Detección de transición: `level_manager_check_transitions()`

Devuelve un `LevelTransitionResult`:

```c
typedef struct {
    uint8_t triggered;
    uint8_t target_level, target_room;
    uint8_t spawn_at_exit;
    int32_t custom_spawn_x, custom_spawn_y; // -1 si no aplica
    DoorTransitionType door_transition;     // NONE / ENTER_DOOR / EXIT_DOOR
    int8_t transition_door_idx;             // índice o -1
} LevelTransitionResult;
```

Orden de evaluación:

1. **Puertas** activas (ver [puertas-dinamicas.md](puertas-dinamicas.md)).
2. **Borde izquierdo** (`many_ptr->x <= 0`): con `many_ty = (mid_y) >> 4`:
   - Si hay abertura activa que contiene `many_ty` y `target_room > 0`: transición a la sala
     (y nivel si `target_level > 0`) con `spawn_at_exit = 1` y coordenadas
     `target_x/target_y` si son ≥ 0.
   - Si `many_ty` cae dentro de **alguna** abertura configurada (aunque no esté activa, es
     decir el hueco está tapado), no hay transición automática (el borde no se omitió). Esta
     comprobación evita atravessar por un hueco cerrado.
   - Si `currentRoom > 1`: transición a `currentRoom - 1`, `spawn_at_exit = 1`.
   - Si `currentLevel > 1` y no hay puerta de entrada activa: transición al nivel anterior,
     última sala, `spawn_at_exit = 1`.
3. **Borde derecho** (`many_ptr->x >= pixel_width - MANY_COLLISION_WIDTH`): simétrico:
   - Abertura activa con destino → usa destino, `spawn_at_exit = 0`.
   - Hueco cerrado → sin transición.
   - Si `currentRoom < rooms` → `currentRoom + 1`, `spawn_at_exit = 0`.
   - Si `currentLevel < LEVELS_COUNT` y no hay puerta de salida activa → nivel siguiente,
     sala 1, `spawn_at_exit = 0`.
4. **Techo** (`(many->y >> 8) <= 0`): solo por abertura activa con `target_room > 0`;
   `custom_spawn_x` por defecto es la X actual; `custom_spawn_y` `target_y` o -1.
5. **Piso** (`(many->y >> 8) >= pixel_height - MANY_COLLISION_HEIGHT`): solo por abertura
   activa con `target_room > 0`; `custom_spawn_x` por defecto la X actual; `custom_spawn_y`
   `target_y` o 1.

Notas:

- Los destinos "automáticos" (sin abertura con `target_room`) solo existen en los bordes
  izquierdo/derecho. Techo y piso requieren abertura con destino.
- La comprobación de "hueco cerrado" solo se aplica en paredes (izquierda/derecha).
- `level_border_find_opening_at` exige `opening->active` y `start <= pos < start + size`;
  `level_border_has_opening_at` ignora `active`.

## 4. Zonas de activación y mensajes

`level_manager_update_opening_activations(many_ptr, &out_message, &out_opening_id)` se llama
en cada frame del bucle de gameplay (cuando no hay banner):

1. Si hay una animación de abertura activa, avanza la animación y devuelve 1 si sigue.
2. Si no, intenta arrancar una **solicitud pendiente** (`level_manager_start_pending_opening`)
   — las solicitudes las ponen acciones de evento (ver abajo) — y devuelve 1 si arrancó.
3. Recorre todas las aberturas de todos los lados:
   - Solo considera `activation_enabled && !opening->active`.
   - Calcula el centro de Many (`x + w/2`, `(y>>8) + h/2`) y prueba si está dentro del
     rectángulo de zona centrado en `activation_x/y` con semiancho/semialto.
   - Al **entrar** en la zona (flip `0 → 1` de `s_opening_zone_inside[side][i]`) y si la
     abertura tiene `activation_message`, escribe `out_message` y `out_opening_id` (el `id`
     estable). El llamador lo muestra con `event_banner_trigger_opening_message(...)`.
   - Si `required_progress_id != 0` y no está en el progreso, **no** abre (solo muestra el
     mensaje).
   - Si pasa el requisito, llama a `level_manager_begin_opening_animation(side, i, opening, 1)`
     (target activo) y devuelve 1.

### Ejemplo: nivel 1, sala 4

Abertura derecha con `id = OPENING_ID_L1_R4_BELMONT`, `active = 0`,
`progress_id = LEVEL_PROGRESS_L1_R4_BELMONT_DOOR_OPEN`,
`required_progress_id = LEVEL_PROGRESS_VAMPIRE_KILLER`, mensaje
`"Solo Belmonts pueden pasar"`. Al acercarse, se muestra el banner; si el jugador aún no
tiene el flag de Vampire Killer, la abertura no se abre. Una vez abierta, su estado se
conserva independientemente del flag que representa la reliquia.

### Ejemplo: nivel 1, sala 2

Abertura de piso con destino nivel 2/sala 1, `active = 0`,
`progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_DOOR`,
`required_progress_id = LEVEL_PROGRESS_IORI_HIDEOUT_KEY`. Al acercarse con la llave (flag
activo), se abre con animación; además, su estado queda persistido en el `progress_id`.

## 5. Animación de apertura/cierre

Constantes: `OPENING_ANIMATION_STEPS = 12`, `OPENING_ANIMATION_TICK_FRAMES = 3`.

Estado único `s_opening_animation`:

```c
typedef struct {
    uint8_t active, side, opening_index, step, timer, target_active;
    uint16_t hidden_positions;
} LevelOpeningAnimation;
```

### Abrir (`target_active = 1`)

- `level_manager_begin_opening_animation(side, index, opening, 1)`:
  - Valida `opening->size > 0`, que no haya estado ya igual, que el borde no esté omitido y
    que el hueco quepa en el eje (`start + size <= axis_limit`).
  - No toca la colisión: la apertura física se aplica al final; durante la animación se
    **ocultan** tiles (`tile->active = 0`) de derecha a izquierda.
- `level_manager_advance_opening_animation()` cada tick (3 frames):
  - `progress = size * step / 12`.
  - Oculta tiles hasta `progress` (`level_manager_hide_opening_positions`) y actualiza
    `hidden_positions`.
  - Al completar los 12 pasos llama a
    `level_manager_set_opening_active(level, room, side, index, 1)`, que pone
    `active = 1`, actualiza el progreso y **regenera la geometría** de la sala
    (`level_manager_rebuild_current_room_geometry`).

### Cerrar (`target_active = 0`)

- Al iniciar, `begin_opening_animation`:
  - Llama primero a `level_manager_set_opening_active(..., 0)` (rechaza cerrar si Many
    ocupa el espacio que se volvería sólido), lo que regenera la sala con la abertura
    tapada.
  - Luego **oculta** todos los tiles del hueco (`hidden_positions = size`) para que
    paradójicamente se vea cerrar: durante la animación los tiles se **vuelven a mostrar**
    progresivamente de derecha a izquierda (`level_manager_show_opening_positions`), con lo
    que visualmente se "rellena" el hueco hasta que la geometría deja ver los tiles sólidos.
- La colisión se aplica desde el primer instante (ya se llamó a `set_opening_active`).

### `level_manager_hide_opening_positions` / `show_opening_positions`

Iteran `pos` de `from` a `to`, calculan el eje invertido
(`axis = start + size - 1 - pos`) y recorren `depth` de 0 a espesor-1 calculando la
coordenada `tx`/`ty` del tile:

| Lado | `tx` | `ty` |
|---|---|---|
| FLOOR | `axis` | `height - 1 - depth` |
| CEILING | `axis` | `depth` |
| WALL_LEFT | `depth` | `axis` |
| WALL_RIGHT | `width - 1 - depth` | `axis` |

Solo modifican `tile->active`; la `collision_type` se conserva.

## 6. Cambio de estado de abertura: `level_manager_set_opening_active()`

API pública para abrir/cerrar una abertura por `(level, room, side, index, active)`:

1. Valida rango de nivel/sala, que exista la abertura y `progress_id` válido.
2. Si la sala es la **activa**:
   - Usa la copia runtime de la abertura.
   - **Seguridad**: si se intenta cerrar (`active = 0`) una abertura activa y Many **se
     superpone** con el rectángulo del hueco/grosor (calculado por
     `level_manager_player_overlaps_closed_opening`), devuelve -1.
3. Si la sala **no** es la activa: exige `progress_id != 0` (para que el cambio se aplique
   al entrar); calcula el estado efectivo invirtiendo el `active` base si el flag está.
4. Si el estado pedido coincide con el actual, nada que hacer (0).
5. Rechaza cambiar aberturas de un borde omitido por `skip_border` (-1).
6. Actualiza el progreso: si el estado difiere del `active` base, activa el flag; si vuelve
   al base, lo limpia.
7. Si es la sala activa y difiere, actualiza `runtime_opening->active` y llama a
   `level_manager_rebuild_current_room_geometry()`.

### Reconstrucción de la sala (`level_manager_rebuild_current_room_geometry`)

Guarda cámara, fondos (texturas + conteo) y puertas; regenera con
`level_generate_base(..., s_current_room_data.skip_border)` y `level_draw(...)`; y
restaura cámara, fondos y puertas. No recarga texturas del CD.

## 7. Solicitudes desde eventos: `level_manager_request_opening_state()`

Las acciones `EVENT_ACTION_SET_OPENING_ACTIVE` no llaman directamente a
`set_opening_active`: usan `level_manager_request_opening_state(level, room, side, index,
active)` que:

- Solo acepta la sala actual, borde no omitido, abertura con `progress_id` válido y
  `side` válido.
- Deduplica solicitudes por `(side, opening_index)` actualizando el `active`.
- Rechaza si hay una animación en curso sobre la misma abertura con destino distinto.
- Si el estado ya es el pedido, no encola nada.
- Encola en `s_opening_requests[OPENING_REQUESTS_MAX]` (max `(WALL_RIGHT+1) *
  LEVEL_MAX_OPENINGS`).

El bucle de gameplay procesa las solicitudes en `level_manager_start_pending_opening()`
dentro de `level_manager_update_opening_activations()`, de modo que la animación se
dispara en el flujo del juego (no dentro del evaluador de eventos) y evita cerrar una
abertura ocupada por Many (si la ocupada, espera al siguiente frame).

## 8. Progreso de aberturas

- `level_manager_apply_opening_progress(border)` (al cargar la sala): por cada abertura con
  `progress_id != 0` presente en el bitset, **invierte** su `active` base. Es decir, el flag
  significa "el estado difiere del configurado".
- Reglas de ejemplo: `EVENT_RULE_L2_IORI_ROOM_ENTER` cierra las aberturas de la sala 6 del
  nivel 2 al entrar (si Iori no está derrotado); `EVENT_RULE_L2_IORI_DEFEATED` las vuelve a
  abrir al derrotar a Iori.

## 9. Resumen del ciclo de una apertura con requisito

```
Many entra en la zona de activación
  → level_manager_update_opening_activations devuelve mensaje + opening_id
  → banner muestra el mensaje (event_banner_trigger_opening_message)
  → si required_progress_id está en progreso:
        begin_opening_animation(target=1)
        → cada 3 frames oculta 1/12 del hueco
        → al final: set_opening_active(1) + regenerar geometría
  → si no, la abertura sigue tapada
Después, al cruzar el hueco (borde con abertura activa):
  → check_transitions usa target_room/target_level/target_x/y
  → fade a negro → carga de la sala destino
```
