# Configuración de niveles y salas

Explica cómo se definen los niveles y salas (paredes, plataformas, reliquias, enemigos,
puertas, fondos), cómo se registran y cómo se combinan la configuración estática con la
geometría procedimental.

## 1. Estructuras de configuración

Definidas en `helpers/level/level_manager.h`:

### `LEVEL_DATA` (una sala)

```c
typedef struct {
    uint16_t width_tiles, height_tiles;
    LevelSkipBorder skip_border;               // qué bordes omitir y sus aberturas
    LEVEL_ORIENTATION level_orientation;       // HORIZONTAL o VERTICAL
    uint8_t background_indices[BACKGROUND_MAX]; // índices dentro de bgname del nivel
    uint8_t background_count;                  // 0 = usar todos los fondos del nivel
    MiscObject miscObjects[ARRAY_TWENTY];      // 20 objetos
    Enemy enemies[MAX_ROOM_ENEMIES];           // 12 enemigos
} LEVEL_DATA;
```

### `LEVEL_WORLD` (un nivel)

```c
typedef struct {
    char tilename[20];             // nombre del TIM del tileset
    char bgname[4][20];            // hasta 4 TIM de fondo
    LevelDoor enter_door, exit_door; // puertas de entrada/salida del nivel
    LEVEL_DATA level_data[LEVEL_MAX_ROOMS]; // hasta 10 salas
    uint8_t rooms;                 // número de salas configuradas
} LEVEL_WORLD;
```

Límites en `helpers/level/level_generator.h` y `level_progress.h`:

- `LEVEL_MAX_WIDTH = 128`, `LEVEL_MAX_HEIGHT = 64` tiles (16×16 px cada tile).
- `BACKGROUND_MAX = 4`, `LEVEL_MAX_DOORS = 8`, `LEVEL_MAX_OPENINGS = 4` por borde.
- `LEVELS_COUNT = 8`, `LEVEL_MAX_ROOMS = 10`, `ARRAY_TWENTY = 20`,
  `MAX_ROOM_ENEMIES = 12`.
- Orientación: `LEVEL_HORIZONTAL` guarda tiles como `tiles[ty][tx]`;
  `LEVEL_VERTICAL` como `tiles[tx][ty]` (para salas altas y estrechas). En vertical se
  intercambian los límites máximos de ancho/alto (`level_init`).

## 2. Registro de niveles

- `world/level_config.c` define el array constante `LEVELS_INFO[LEVELS_COUNT]` con punteros a
  `level01_data` … `level08_data`.
- Cada `world/levelNN_data.c` declara `const LEVEL_WORLD levelNN_data` con inicializadores
  designados (`.width_tiles = ...`, `.miscObjects = {...}`, etc.).
- `helpers/level/level_manager.c` consulta la configuración con
  `LEVELS_INFO[level - 1]`.

Estado actual de salas por nivel (`.rooms`):

| Nivel | Tileset | Fondos | Rooms | Builder procedural |
|---|---|---|---|---|
| 1 | TLSTEXT | BGEXT | 4 | `level_01_builder` |
| 2 | TLSTEXT | BGEXT | 8 | `level_02_builder` |
| 3 | TLSTENT | BGENT | 3 | `level_03_builder` |
| 4–8 | — | — | 0 | — |

`level_draw()` (en `level_manager.c`) hace el despacho por nivel. Los niveles
4–8 están deshabilitados hasta que se incorporen sus assets y configuración.

## 3. De configuración a mundo: `level_manager_load_room()`

El flujo de carga de una sala es:

1. Validar `currentLevel` (1..8) y `currentRoom` (1..`rooms`).
2. Limpiar efectos visuales transitorios (`misc_hit_effects_clear`,
   `misc_death_flames_clear`).
3. **Copiar la sala** desde la configuración constante al buffer estático:
   `memcpy(&s_current_room_data, &level_info->level_data[room-1], ...)`.
4. Reiniciar estado de animación/solicitudes de aberturas.
5. **Aplicar progreso a las aberturas** (`level_manager_apply_opening_progress`): por cada
   abertura con `progress_id` activo en el bitset, invierte su estado `active` respecto de
   la configuración base.
6. **Validar**:
   - `progress_id` de aberturas ≤ `LEVEL_PROGRESS_MAX_ID`.
   - `required_progress_id` de aberturas ≤ máximo.
   - Objetos: `progress_id` válido; las reliquias (`type > 0 && type < MISC_CANDLE`) deben
     tener `progress_id` distinto de 0.
   - Enemigos: `progress_id` válido.
7. **Restablecer objetos temporales**:
   - Si `misc->initial_state_saved` o es objeto temporal (`type >= MISC_CANDLE`) activo en
     base: guarda estado inicial una vez y lo restablece (tipo, posición, velocidad, frame,
     color).
   - Los objetos `>= MISC_CANDLE` reaparecen con su `active` base; si eran `MISC_CASH`,
     vuelven a ser `MISC_CANDLE` [todo: la posición original de la vela no se restaura,
     comentario TODO en el código].
   - Si el `progress_id` del objeto está en progreso, se desactiva (`active = 0`), de modo
     que reliquias y objetos recogidos no reaparecen.
8. **Restablecer enemigos**:
   - Si el `progress_id` del enemigo está en progreso, se elimina (`type = ENEMY_NONE`,
     `active = 0`).
   - Si no, se conserva la posición inicial (`initial_x`/`initial_y` si estaban a 0), se
     guarda el `active` configurado, se llama a `enemy_reset(enemy)` y se restaura el
     `active` configurado.
9. **Aplicar acciones de eventos** de reglas completadas para la sala actual
   (`level_manager_apply_room_event_actions`): visibilidad de entidades y estado de objetos.
10. **Cargar texturas** desde CD solo si cambió el nivel:
    - Tileset `\ASSETS\IMG\TEXTURES\TILESETS\<tilename>.TIM` (si difiere del cacheado).
    - Cada fondo `\ASSETS\IMG\TEXTURES\BCKG\<bgname>.TIM`.
    - Caché estática `s_cached_level`, `s_cached_tilename`, `s_background_tim`.
11. **Generar el tilemap base** con `level_generate_base(...)` (perímetro según
    `skip_border`).
12. **Geometría procedural** con `level_draw(level, room, ...)`.
13. **Asignar fondos**: si la sala define `background_count > 0`, selecciona los índices
    indicados; si es 0, usa todos los fondos del nivel.
14. **Configurar puertas del nivel**: `enter_door` solo si `currentRoom == 1`;
    `exit_door` solo si `currentRoom == rooms`.

Si cualquier validación falla, imprime un mensaje con nivel/sala/borde/índice y devuelve un
código negativo; `gameplay_main` muestra error y sale del bucle.

## 4. Geometría: perímetro, plataformas, paredes, escaleras

Todas las funciones viven en `helpers/level/level_generator.c` y escriben en el
`DynamicLevel` (tiles con `u`, `v`, `collision_type`, `active`).

### Tema de texturas (`LevelThemeTextures`)

`level_manager_get_default_theme()` devuelve `s_default_theme` con coordenadas UV del
tileset para: piso, relleno, pared, techo, plataforma (izq/relleno/der), colina
(izq/relleno/base/der), escalón (izq/base/der/base) y tile de fondo. El campo `collision`
de cada definición determina el tipo de colisión.

### `level_build_border()`

Dibuja el perímetro respetando `LevelSkipBorder`:

- **Paredes laterales**: grosor 2 tiles; omite un borde si `skip_wall_left` /
  `skip_wall_rigth`. No dibuja tiles dentro de las aberturas activas
  (`is_in_opening`).
- **Techo**: grosor 1; omite si `skip_ceiling`; respeta `ceiling_openings`.
- **Piso**: grosor 3; omite si `skip_floor`; respeta `floor_openings`. La capa superior usa
  `floor_tile` y las inferiores `filled_tile`.

`level_generate_base()` llama a `level_init()` (dimensiones acotadas, cámara a 0, limpia
tiles/puertas) y luego a `level_build_border()` con piso 3, techo 1, paredes 2.

### `level_add_platform(level, tx, ty, length, l, f, r, is_oneway)`

Coloca una plataforma horizontal de `length` tiles: tile izquierdo, relleno y derecho.
`is_oneway` fija la colisión a `TILE_COLL_ONEWAY` (atravesable desde abajo) o
`TILE_COLL_SOLID`.

### `level_add_wall(level, tx, ty, width, height, hill, use_top, top, use_down, down)`

Crea una pared o columna rectangular con tiles opcionales de borde superior e inferior.

### `level_add_stairway(level, theme, tx, ty, lower_w, lower_h, steps, step_h, base_w, upper_h, with_base, with_border, direction)`

Construye una escalera de 45° con plataforma baja, `steps` escalones y plataforma alta.
`tx`, `ty` indican la esquina superior de la plataforma alta y el dibujo crece hacia
abajo. `step_h = 0` conserva las alturas progresivas originales; un valor distinto fija
la altura total de todos los escalones, incluido el tile de rampa. `upper_h = 0` conserva la altura original
(`steps + 1`); otro valor fija la altura de la plataforma alta.
El relleno interior de ambas plataformas usa `stairwayf_tile`.
`lower_h` representa la altura total de la plataforma inferior, incluyendo su
superficie; `0` conserva una altura mínima de 1 tile.
Cuando `upper_h` tiene un valor explícito, la última fila de la plataforma superior
usa `hillb_tile`.
Cada escalón usa `stairway_tile` en la superficie y `stairwayb_tile` inmediatamente
debajo. Para alturas mayores, las filas intermedias usan `stairwayf_tile` y la última
fila usa `hillb_tile`. Un escalón de altura 2 se compone únicamente de `stairway_tile`
y `stairwayb_tile`; las escaleras orientadas a la derecha reflejan las texturas
horizontalmente. El relleno intermedio usa siempre `stairwayf_tile`. Cuando
`step_h = 0`, el último tile del relleno progresivo también usa `stairwayf_tile`;
con altura explícita, el último tile usa `hillb_tile`. `with_base` determina si la
última fila de la plataforma inferior usa `hillb_tile`. Cuando `upper_h` y `step_h`
están sin definir, la base inferior conserva el ancho completo de la escalera
(`lower_w + steps + base_w`); con cualquier altura explícita ocupa únicamente
`lower_w`. En ambos casos respeta la altura total `lower_h`.
`STAIRWAY_LEFT` sube hacia la izquierda (tiles `TILE_COLL_STAIR_LEFT`, rampa `\`);
`STAIRWAY_RIGHT` sube hacia la derecha (`TILE_COLL_STAIR_RIGHT`, rampa `/`). La superficie
de la rampa se calcula en `level_get_stair_surface_y` con la coordenada X dentro del tile.

### `level_fill_rect(...)`

Rellena un rectángulo de tiles con una definición de textura/colisión.

### Builders por nivel

- `world/level01.c`: sala 2 con escaleras laterales y centrales; sala 3 con una pared
  flotante; salas 1 y 4 sin geometría extra.
- `world/level02.c`: salas 1–5 con plataformas/escaleras (sala 2 alterna paredes y
  plataformas cada 10 filas; sala 3 con varias escaleras; sala 4 con columnas y
  plataformas; sala 5, la más grande, con múltiples escaleras y plataformas); sala 6 con
  una pared.
- `world/level07.c`: sala 1 vacía; sala 2 con plataformas alternadas cada 10 filas.

## 5. Objetos, enemigos y puertas en la configuración

- **`MiscObject`** (`gameplay/misc.h`): tipo (`RELIC_*` < `MISC_CANDLE`, luego velas,
  dinero, life up, poción), posición, color, `active`, `value`, `progress_id`, `id` estable.
  `boss_reward` marca recompensas de cualquier jefe; al activarse esperan el final de
  la animación de muerte, descienden con un haz aditivo, permanecen dos segundos en el aire
  y luego caen al suelo conservando su efecto; reproducen efectos sonoros de aparición y recogida. Los builders de
  eventos usan `id` para referirse a objetos.
- **`Enemy`** (`gameplay/enemy.h`): `type` (`ENEMY_BAT`, `ENEMY_ZOMBIE`,
  `ENEMY_SKELETON`, `ENEMY_BLOODY_ZOMBIE`, `ENEMY_FLYING_DEMON`, `ENEMY_IORI`,
  `ENEMY_OZIEL`), `id` estable, `progress_id`, campos de conversación
  (`conversation_id`, `conversation_trigger`, `conversation_range_x`, etc.), posición y
  `active`. En el archivo de datos solo se indican los campos que interesan; el resto los
  rellena `enemy_init`/`enemy_reset` según el tipo.
- **`LevelDoor`**: se configura a nivel de nivel (`enter_door`/`exit_door`) con posición,
  `rotateu`, `open`, `active` y, opcionalmente, `target_level`, `target_room`, `target_x`
  y `target_y`. Un destino ≤ 0 es automático; en las coordenadas se debe usar explícitamente
  `-1` para conservar el spawn automático, porque `0` es una coordenada válida. Las puertas
  activas se añaden al `DynamicLevel` al cargar la sala correspondiente (ver
  [puertas-dinamicas.md](puertas-dinamicas.md)).

## 6. Datos de ejemplo: nivel 1

- Sala 1: 40×15, fondo 0, 3 velas, borde izquierdo y techo omitidos, abertura derecha
  (tiles 0..14) hacia sala 2 en `(34, 32)`.
- Sala 2: 40×25, velas, abertura izquierda hacia sala 1, dos aberturas derechas (hacia
  salas 4 y 3), y una abertura en el piso hacia el nivel 2/sala 1 con `progress_id`
  `LEVEL_PROGRESS_IORI_HIDEOUT_DOOR`, zona de activación con requisito
  `LEVEL_PROGRESS_IORI_HIDEOUT_KEY`.
- Sala 3: 20×15, reliquia `RELIC_IORI_HIDEOUT_KEY` con `id` estable y `progress_id`
  `LEVEL_PROGRESS_IORI_HIDEOUT_KEY`, y enemigo `ENEMY_OZIEL` con conversación manual.
- Sala 4: 40×15, abertura derecha hacia el nivel 3 con `OPENING_ID_L1_R4_BELMONT`, estado
  persistente `LEVEL_PROGRESS_L1_R4_BELMONT_DOOR_OPEN`, requisito
  `LEVEL_PROGRESS_VAMPIRE_KILLER` y mensaje `"Solo Belmonts pueden pasar"`.

## 7. Relación con otros mecanismos

- **Progreso**: los `progress_id` de objetos/enemigos/aberturas se consultan en
  `LevelProgress` (ver [sistema-de-guardado-y-progreso.md](sistema-de-guardado-y-progreso.md)).
- **Eventos**: las acciones de reglas completadas se aplican al cargar la sala (ver
  [mecanismo-de-eventos.md](mecanismo-de-eventos.md)).
- **Colisiones y render**: el tilemap generado lo consume `level_generator.c` (ver
  [generador-de-niveles-y-colisiones.md](generador-de-niveles-y-colisiones.md)).
- **Fondos**: se renderizan con parallax según la cantidad (ver documento de renderizado).
