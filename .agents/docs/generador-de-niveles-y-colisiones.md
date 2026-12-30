# Generador de niveles, colisiones, cámara y render de tiles

Describe la estructura `DynamicLevel` (el tilemap en memoria), los tipos de colisión, cómo se
resuelve el movimiento de las entidades, cómo se actualiza la cámara y cómo se dibujan los
tiles y fondos.

## 1. `DynamicLevel`

Definida en `helpers/level/level_generator.h`:

```c
typedef struct {
    uint16_t width, height;          // en tiles
    uint32_t pixel_width, pixel_height;
    LEVEL_ORIENTATION level_orientation;
    CD_TEXTURE *tileset;
    CD_TEXTURE background[BACKGROUND_MAX];
    uint8_t background_count;
    TileTextureDef bg_tile;
    uint8_t use_bg_tile;
    RGBColor background_color;
    uint8_t use_background_color;
    LevelCamera camera;
    LevelTile tiles[LEVEL_MAX_HEIGHT][LEVEL_MAX_WIDTH]; // 64 x 128
    LevelDoor doors[LEVEL_MAX_DOORS];
    uint8_t door_count;
    LevelElement elements[LEVEL_MAX_ELEMENTS];
    uint8_t element_count;
} DynamicLevel;
```

- Cada `LevelTile` tiene `u`, `v` (coordenada en el tileset, en píxeles de UV),
  `collision_type`, `active` (1 = renderizable) y `flip_u` (reflejo horizontal).
  Las banderas de render comparten un byte, así que el tilemap conserva su tamaño.
- `active = 0` significa aire (no se dibuja). Su `collision_type` puede seguir siendo
  `TILE_COLL_SOLID`, lo que se aprovecha en la animación de aberturas para ocultar/mostrar
  tiles sin cambiar la colisión (ver [aberturas-y-transiciones.md](aberturas-y-transiciones.md)).
- La instancia estática única vive en `level_manager.c` (`static DynamicLevel s_current_level`)
  para no poner ~8,5 KB en el stack.
- Cada habitación puede sustituir el relleno de `bg_tile` por un color sólido con
  `.background_color = {.r = ..., .g = ..., .b = ...}` y
  `.use_background_color = 1` en su `LEVEL_DATA`. Si no se habilita, se conserva el
  comportamiento existente basado en `bg_tile`.
- El mismo color puede configurarse por defecto en `LEVEL_WORLD`. La habitación tiene
  prioridad cuando activa su propio color; de lo contrario, usa el color del nivel.
- El acceso a tiles pasa por `level_tile_at()` / `level_tile_at_const()`, que **transponen**
  el índice según la orientación:
  - `LEVEL_HORIZONTAL`: `tiles[ty][tx]`
  - `LEVEL_VERTICAL`: `tiles[tx][ty]`

## 2. Tipos de colisión del tile (`TileCollisionType`)

| Valor | Nombre | Comportamiento |
|---|---|---|
| 0 | `TILE_COLL_NONE` | Libre (fondo sin colisión). |
| 1 | `TILE_COLL_SOLID` | Bloquea piso, pared y techo. |
| 2 | `TILE_COLL_ONEWAY` | Plataforma atravesable desde abajo (semi-sólida). |
| 3 | `TILE_COLL_STAIR_LEFT` | Rampa que sube hacia la izquierda (`\`). |
| 4 | `TILE_COLL_STAIR_RIGHT` | Rampa que sube hacia la derecha (`/`). |
| 5 | `TILE_COLL_SLOPE_LEFT_HIGH` | Mitad alta de una rampa 2:1 que sube hacia la izquierda. |
| 6 | `TILE_COLL_SLOPE_LEFT_LOW` | Mitad baja de una rampa 2:1 que sube hacia la izquierda. |
| 7 | `TILE_COLL_SLOPE_RIGHT_HIGH` | Mitad alta de una rampa 2:1 que sube hacia la derecha. |
| 8 | `TILE_COLL_SLOPE_RIGHT_LOW` | Mitad baja de una rampa 2:1 que sube hacia la derecha. |

Fuera de los límites del mapa, `level_get_tile_collision()` devuelve `TILE_COLL_SOLID`.

## 3. Consultas de colisión

### `level_get_tile_collision(level, tx, ty)`

Tipo de colisión de un tile; fuera de rango = sólido.

### `level_point_is_solid(level, world_x, world_y)`

Convierte a tile (`>> 4`) y devuelve si es sólido. Fuera del mapa = sólido.

### `level_check_box_collision(level, x, y, w, h)`

Comprueba si un AABB en coordenadas de mundo toca algún tile sólido o sale del mapa.
Itera los tiles `start_tx..end_tx`, `start_ty..end_ty`.

### `level_get_stair_surface_y(level, x, feet_y, &out_floor_y)`

Busca (en ±2 tiles verticales alrededor de `feet_y`) un tile de rampa en la columna de
`x` y calcula la altura exacta de la superficie:

- `TILE_COLL_STAIR_LEFT`: `y = (ty << 4) + offset_x` (bajo a la derecha, alto a la
  izquierda).
- `TILE_COLL_STAIR_RIGHT`: `y = (ty << 4) + (15 - offset_x)` (bajo a la izquierda, alto a
  la derecha).
- `TILE_COLL_SLOPE_LEFT_HIGH`: `y = (ty << 4) + (offset_x >> 1)`.
- `TILE_COLL_SLOPE_LEFT_LOW`: `y = (ty << 4) + 8 + (offset_x >> 1)`.
- `TILE_COLL_SLOPE_RIGHT_HIGH`: `y = (ty << 4) + 7 - (offset_x >> 1)`.
- `TILE_COLL_SLOPE_RIGHT_LOW`: `y = (ty << 4) + 15 - (offset_x >> 1)`.

Las rampas 2:1 se colocan con la mitad `HIGH` seguida de la mitad `LOW` para subir
hacia la izquierda. Para subir hacia la derecha se refleja cada textura y se coloca
`LOW` seguida de `HIGH`.

Devuelve `true` si encontró superficie.

### `level_add_tile(level, tx, ty, tile, orientation)`

Coloca un único tile con su definición directa de textura y colisión. La orientación
rota simultáneamente el dibujo UV y la geometría de sus rampas:

```c
level_add_tile(level, 10, 8, custom_tile, TILE_ORIENTATION_NORMAL);
level_add_tile(level, 10, 9, custom_tile, TILE_ORIENTATION_VERTICAL);
```

Valores disponibles: `TILE_ORIENTATION_NORMAL`, `TILE_ORIENTATION_HORIZONTAL`,
`TILE_ORIENTATION_VERTICAL` y
`TILE_ORIENTATION_HORIZONTAL_VERTICAL`.

Las orientaciones reflejan la textura y su perfil de colisión en U, V o ambos ejes.
`level_set_tile()` mantiene su comportamiento anterior y equivale a usar
`TILE_ORIENTATION_NORMAL`.

## 4. Resolución de movimiento: `level_resolve_entity_collision()`

Firma:

```c
void level_resolve_entity_collision(const DynamicLevel *level,
    int32_t *io_x, int32_t *io_y, int32_t *io_vx, int32_t *io_vy,
    int32_t w, int32_t h, int32_t ignored_oneway_ty, bool *is_grounded);
```

Pasos:

1. **Límites del mapa**: acota `x` a `[0, pixel_width - w]` y `y` a `[0, pixel_height - h]`.
   Si toca los bordes, anula la velocidad correspondiente.
2. **Eje horizontal**:
   - Si `vx > 0`, revisa la columna del borde derecho (`(new_x + w - 1) >> 4`) en el rango
     de filas del cuerpo; si encuentra sólido, pega el borde izquierdo a `check_tx << 4` y
     `vx = 0`.
   - Si `vx < 0`, igual con el borde izquierdo (`new_x >> 4`), pegando a `(check_tx + 1) << 4`.
   - El rango de filas es ligeramente reducido por arriba (`y + 2`) y por abajo
     (`y + h - 6`, o `y + h - 18` si está sobre una escalera), para no "atorarse" con el
     piso o las rampas.
3. **Eje vertical**:
   - Si `vy < 0` (subiendo): revisa la fila del techo (`new_y >> 4`) en el rango de
     columnas del cuerpo (con margen `+4`/`-5`); si es sólido, pega a `(check_ty + 1) << 4`
     y `vy = 0`.
   - Si `vy >= 0` (cayendo o en suelo): revisa la fila de los pies (`(new_y + h - 1) >> 4`).
     - `SOLID` → aterriza: `new_y = (check_ty << 4) - h`, `vy = 0`, `grounded = true`.
     - `ONEWAY` (y no es la fila ignorada `ignored_oneway_ty`) → solo colisiona si los pies
       estaban en/por encima del borde superior en el frame anterior:
       `old_feet_y <= plat_top_y + 4 && new_feet_y >= plat_top_y`.
   - **Escaleras**: si los pies cruzan la superficie de rampa (margen
     `new_feet_y >= stair_y - 4 && old_feet_y <= stair_y + 12`), encaja a
     `new_y = stair_y - h`, `vy = 0`, `grounded = true`.
4. **Detección de soporte** (si aún no está en suelo y `vy >= 0`):
   - Si los pies están exactamente en el borde de un tile (`(support_y & 15) == 0`) y en esa
     fila hay `SOLID` u `ONEWAY` (no ignorado), `grounded = true`.
   - Si los pies están 1–2 px por encima del borde de un tile sólido/oneway, ajusta
     `new_y = floor_top - h` (ayuda al salir de una rampa).
   - Si los pies están a ±6 px de una superficie de escalera, encaja a `stair_y - h`.
5. Escribe `io_x/y/vx/vy` y `*is_grounded`.

### Parámetro `ignored_oneway_ty`

Permite atravesar una plataforma one-way desde arriba. Many lo usa al pulsar ABAJO + CRUZ
para bajar de una plataforma: calcula la fila de soporte
(`many_oneway_support_row`, que devuelve la fila si los pies están exactamente en el borde
de un tile `ONEWAY`), la guarda en `drop_through_row` y la pasa como `ignored_oneway_ty`.
Cuando los pies bajan de `drop_through_row * 16 + 4`, se limpia.

`level_resolve_entity_collision` también lo usan otros sistemas (p. ej. la caída de Iori
durante su muerte, o la física de la muerte de Many) pasando `-1` para no ignorar nada.

## 5. Cámara

En `level_generator.c`:

- `LevelCamera { x, y, viewport_w, viewport_h }`, con viewport 320×240.
- `level_update_camera(level, target_x, target_y, target_w, target_h)` centra la cámara en
  el objetivo:
  `cam_x = target_x + target_w/2 - 160`, `cam_y = target_y + target_h/2 - 120`.
- `level_set_camera_pos()` acota a `[0, pixel_width - viewport_w]` y
  `[0, pixel_height - viewport_h]` (mínimo 0 si la sala es más pequeña que la pantalla).
- `level_get_camera_pos()` devuelve la posición.

`gameplay_render_room()` actualiza la cámara con la posición de Many (salvo cuando Many
está en `MANY_STATE_DIED`, en cuyo caso no se mueve la cámara) antes de renderizar.

## 6. Render del nivel (`level_render`)

1. **Relleno de fondo**: cuando no hay fondos o hay 1–2, dibuja un color sólido si
   `use_background_color` está activo; ese color tiene prioridad sobre `bg_tile`. Si no hay
   color configurado y `use_bg_tile` está activo, dibuja el tile de fondo (`bg_tile`) en la
   zona inferior de la pantalla.
2. **Imágenes de fondo** (`render_background_row`) con parallax horizontal:
   - Cada imagen se repite a lo ancho usando sus dimensiones reales (`image_width`,
     `image_height`). Las dimensiones se conservan al cargar el TIM y se convierten
     de words de VRAM a píxeles según el modo de color.
   - Los assets de nivel usan TIM de 4bpp. El desplazamiento U dentro de su
     TPage se deriva de `image_x` y del modo TIM; no debe asumirse que un word
     de VRAM equivale siempre a un píxel.
   - Las CLUT embebidas de los tilesets/fondos pueden compartir coordenadas.
     `level_manager` las carga en slots separados de 16 words desde
     `(0, 480)` para que una carga no sobrescriba la paleta anterior.
   - `scroll_x = camera.x * parallax_q8 >> 8`; `parallax_q8` es 64 (1/4 de velocidad) o
     128 (1/2).
   - Según `background_count`:
     - 1 según `background_layout`:
       - Configuración predeterminada: una fila en `y=0`, parallax 64.
       - `BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC`: repite la imagen horizontalmente
         sin scroll.
       - `BACKGROUND_LAYOUT_VERTICAL_MOSAIC`: repite la imagen horizontal y
         verticalmente hasta cubrir la pantalla, sin scroll.
     - 2 según `background_layout`:
       - `BACKGROUND_LAYOUT_HORIZONTAL_MOSAIC_VERTICAL_IMAGES`: bg 0 en
         `y=0` y bg 1 inmediatamente debajo; ambas se repiten horizontalmente.
       - `BACKGROUND_LAYOUT_HORIZONTAL_ALTERNATE`: bg 0 y bg 1 se alternan
         horizontalmente en la misma fila.
       - `BACKGROUND_LAYOUT_VERTICAL_ALTERNATE`: bg 0 y bg 1 se alternan
         verticalmente y cada fila se repite horizontalmente.
     - 3: fila superior alternando bg 0/1 (parallax 64) y bg 2 debajo del mayor
       alto de la fila superior (parallax 128).
     - Se ignoran configuraciones con 4 fondos o más.
   - El origen UV se calcula con `background_uv_origin` a partir de `CD_TEXTURE` (`image_x`,
     `image_y`, modo).
3. **Tiles visibles** (frustum culling): calcula `start_col..end_col` y `start_row..end_row`
   desde la cámara (`>> 4`) acotados al mapa; por cada tile con `active`, lo dibuja en
   `screen_x = (tx << 4) - cam_x`, `screen_y = (ty << 4) - cam_y`, con UV `(tile->u, tile->v)`
   y el reflejo horizontal indicado por `tile->flip_u`.
   Usa `Z_TL_SOLID` si `collision_type != TILE_COLL_NONE`, o `Z_TL_TRANS` si es
   `TILE_COLL_NONE`.
4. **Puertas**: por cada puerta activa llama a `door_render_instance(...)` pasando punteros
   a `current_frame` y `timer` de la puerta para animarla (ver
   [puertas-dinamicas.md](puertas-dinamicas.md)).

Los tiles usan `render_poly_ft4_z` con tinte `(128,128,128)` (= sin tinte). Ver
[renderizado-y-pantalla.md](renderizado-y-pantalla.md) para el orden de dibujo (Z).

## 7. `level_row`/`level_col` y orientación vertical

Todo lo anterior (colisiones, cámara, render, conteo de tiles) usa `level_tile_at` o
`level_get_tile_collision`, por lo que funciona igual en salas horizontales y verticales.
En vertical, las coordenadas `tx`/`ty` del builder siguen siendo "columnas y filas
lógicas" del mapa; cambia solo cómo se almacenan en `tiles[][]`.

## 8. Elementos decorativos transparentes con daño

`level_add_element()` registra hasta `LEVEL_MAX_ELEMENTS` regiones rectangulares de
color sin añadir colisión al tilemap. Cada región se expresa en tiles y almacena RGB y
un valor de daño. Se dibuja tile a tile con transparencia aditiva y profundidad
`Z_TL_DECOR`, después de los tiles sólidos y antes de las puertas.

`level_get_element_damage()` comprueba el AABB indicado contra todas las regiones y
devuelve el mayor daño superpuesto junto con el centro horizontal de la región. Many
lo consulta al final de su actualización y pasa ese valor a `many_take_damage()`, por lo
que se reutilizan defensa, knockback, animación de dolor e invulnerabilidad.
