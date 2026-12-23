# Puertas dinámicas y transiciones de nivel

Explica el sistema de puertas (entrada/salida de nivel) y la animación automática de cruce
que acompaña a las transiciones por puerta.

## 1. Dónde se definen

- **Configuración**: `LEVEL_WORLD.enter_door` y `LEVEL_WORLD.exit_door` en cada
  `world/levelNN_data.c` (`LevelDoor`).
- **Estructura**: `LevelDoor` en `helpers/level/level_generator.h`:

```c
typedef struct {
    int32_t x, y;           // posición en píxeles del mundo
    uint8_t rotateu;        // 0 normal, 1 volteada horizontalmente
    uint8_t open;           // 0 cerrada, 1 abierta
    uint8_t active;         // 1 configurada/activa
    uint8_t current_frame;  // frame de animación (0..DOOR_SPRITES-1)
    uint8_t timer;          // temporizador de avance de frame
    uint8_t type;           // DOOR_TYPE_GENERIC / ENTER / EXIT
    int16_t target_room;    // -1 si no configurada
    int16_t target_level;   // -1 si no configurado
    int16_t target_x;       // posición X destino (-1 = automática)
    int16_t target_y;       // posición Y destino (-1 = automática)
} LevelDoor;
```

Constantes (`graphics/door.h`): `DOOR_W_BASE = 13`, `DOOR_H = 81`, `DOOR_SPRITES = 10`.

## 2. Ciclo de vida de las puertas

### Añadir a la sala

En `level_manager_load_room()`:

- Si `level_info->enter_door.active && currentRoom == 1`, llama a
  `level_set_enter_door(&s_current_level, &level_info->enter_door)`.
- Si `level_info->exit_door.active && currentRoom == rooms`, llama a
  `level_set_exit_door(&s_current_level, &level_info->exit_door)`.

`level_set_enter_door` / `level_set_exit_door` (en `level_generator.c`) buscan una puerta
activa del mismo tipo; si no existe, la agregan con `level_add_door` (máx.
`LEVEL_MAX_DOORS = 8`). Si existe, actualizan sus campos y la reactivan. También copian
`target_room`, `target_level`, `target_x` y `target_y` a la puerta runtime.

### Render y animación

`level_render()` recorre `level->doors` y, si `active`, llama:

```c
door_render_instance(door->x, door->y, cam_x, cam_y,
                     door->rotateu, door->open,
                     &door->current_frame, &door->timer);
```

`door_render_instance()` (en `graphics/door.c`):

- Usa el frame actual (`door_sprites[frame_idx]`, 10 sprites con distintos anchos, todos
  `DOOR_H` de alto, en el TIM `DOOR.TIM`).
- Calcula `screen_x` (si `rotateu`, invierte el anclaje usando `DOOR_W_BASE`) y `screen_y`.
- Culling: solo dibuja si el sprite intersecta la pantalla 320×240.
- Dibuja con `render_poly_ft4_z(..., Z_DOOR)`.
- **Avanza el frame** cuando el temporizador llega a 8:
  - Si `open` y `frame_idx < DOOR_SPRITES-1` → `frame_idx++`.
  - Si `!open` y `frame_idx > 0` → `frame_idx--`.
  - Reinicia el temporizador y lo incrementa cada llamada.
- La animación se almacena en los propios campos de la puerta (`current_frame`, `timer`),
  por lo que persiste entre frames mientras la puerta siga en el `DynamicLevel`.

La puerta se carga cerrada por configuración (`open = 0`), y se abre cuando Many la cruza
o cuando el flujo de transición lo decide.

## 3. Detección de transición por puerta

En `level_manager_check_transitions(level, room)` (ver
[aberturas-y-transiciones.md](aberturas-y-transiciones.md)), antes de evaluar bordes:

1. Recorre `s_current_level.doors`.
2. Para una puerta `DOOR_TYPE_ENTER` activa: solo aplica si `currentRoom == 1` y existe
   un `target_level` configurado o un nivel anterior. Comprueba la colisión del cuerpo completo
   de Many con la caja visual base de la puerta
   `(door->x, door->y, DOOR_W_BASE, DOOR_H)`. Si choca:
   - `door->open = 1`
   - resultado: `triggered = 1`, `door_transition = TRANSITION_ENTER_DOOR`,
     `transition_door_idx = d`, nivel/sala configurados o, automáticamente, el nivel anterior
     y su última sala, `spawn_at_exit = 1`.
   - `custom_spawn_x/y` toman `target_x/y` cuando sus valores son ≥ 0; -1 conserva el spawn
     automático.
3. Para una puerta `DOOR_TYPE_EXIT` activa: solo aplica si `currentRoom == rooms` y existe
   un `target_level` configurado o un nivel siguiente. Comprueba la colisión del cuerpo completo
   de Many con la caja visual base de la puerta
   `(door->x, door->y, DOOR_W_BASE, DOOR_H)`. Si choca:
   - `door->open = 1`
   - resultado: `triggered = 1`, `door_transition = TRANSITION_EXIT_DOOR`,
     `transition_door_idx = d`, nivel/sala configurados o, automáticamente, el nivel siguiente
     y su primera sala, `spawn_at_exit = 0`.
   - `custom_spawn_x/y` toman `target_x/y` cuando sus valores son ≥ 0; -1 conserva el spawn
     automático.

`transition_door_idx` se inicializa a -1 si la transición no vino de una puerta.

## 4. Animación automática de cruce: `level_manager_play_door_transition()`

Cuando `gameplay_main()` detecta `transition.triggered` y
`transition.door_transition != TRANSITION_NONE`, antes de hacer el fade a negro llama a
`level_manager_play_door_transition(&transition)`.

La función:

1. **Espera a que la puerta termine de abrirse**: mientras
   `door->current_frame < DOOR_SPRITES - 1`, actualiza cámara, renderiza nivel y Many y
   presenta frame (`graphic_display`). La animación avanza porque `level_render()` llama a
   `door_render_instance` con los campos de la puerta.
2. **Mueve automáticamente a Many** a través de la puerta:
   - Determina el sentido de apertura con `door->rotateu`: `0` abre hacia la derecha y
     `1` hacia la izquierda.
   - Avanza a Many en el sentido contrario, hasta `door->x - 32` si la puerta abre hacia
     la derecha, o `door->x + 32` si abre hacia la izquierda.
   - Sin una puerta disponible, conserva el sentido según el tipo de transición.
   - Cada paso actualiza cámara, renderiza y presenta.

Al terminar, `gameplay_main` hace `gameplay_fade_to_black(...)` y pasa a cargar la nueva
sala/nivel con los datos de `transition` (incluido `spawn_at_exit`).

## 5. Posición de aparición: `level_manager_spawn_player()`

Usa `spawn_at_exit`, `custom_spawn_x/y` y las puertas activas de la sala:

- Con coordenadas personalizadas (`custom >= 0`): usa la indicada; la otra se calcula
  (margen o `default_spawn_y`). Mira según la puerta de destino: derecha si `rotateu = 0`,
  izquierda si `rotateu = 1`; sin puerta usa la orientación lateral del spawn.
- Sin coordenadas y `spawn_at_exit`: `x = exit_door->x - MANY_COLLISION_WIDTH - 8` si hay
  puerta de salida activa; si no, `pixel_width - MANY_COLLISION_WIDTH - 32`. Mira a la
  misma orientación de la puerta de salida.
- Sin coordenadas y sin `spawn_at_exit`: `x = enter_door->x + DOOR_W_BASE + 8` si hay
  puerta de entrada activa; si no, `32`. Mira a la misma orientación de la puerta de
  entrada.
- Cuando existe una puerta de destino, su orientación siempre tiene prioridad sobre
  `spawn_at_exit`.

`default_spawn_y = pixel_height - 3*TILE_SIZE - MANY_COLLISION_HEIGHT` (de pie sobre el
piso de 3 tiles).

## 6. Puertas vs. aberturas

- **Puertas** (`LevelDoor`): están en los extremos del nivel (sala 1 / última sala). Por
  defecto conectan niveles contiguos (nivel ± 1), pero pueden configurar un destino de
  nivel/sala y coordenadas concretas. Su detección exige `currentRoom == 1` o
  `currentRoom == rooms`, y **tienen prioridad** sobre los bordes en
  `level_manager_check_transitions`.
- **Aberturas** (`BorderOpening`): huecos en cualquier borde de cualquier sala, definidos
  por sala, con destino arbitrario (nivel/sala/coordenadas), activación opcional y
  progreso. Ver [aberturas-y-transiciones.md](aberturas-y-transiciones.md).

Nota: las puertas se añaden al `DynamicLevel` solo en las salas correspondientes, pero
`level_manager_rebuild_current_room_geometry()` (al cambiar una abertura) preserva
`doors[]` y `door_count` al regenerar la sala, para no perderlas.

El TIM de la puerta no se carga al iniciar `gameplay_main()`. Después de construir cada
habitación, `gameplay.c` comprueba `door_count` y llama a `door_init()` únicamente si la sala
actual contiene una puerta activa (entrada en la primera habitación o salida en la última).
