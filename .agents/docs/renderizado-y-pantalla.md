# Renderizado y pantalla (GPU, doble buffer, orden Z y fade)

Describe cómo se dibuja en pantalla: inicialización de GPU, doble buffer, ordenación de
primitivas (OT con niveles Z), primitivas disponibles, fade a negro y utilidades de UI.

## 1. Inicialización y doble buffer: `graphics/graphic.c`

```c
#define OT_LEN 256
#define PACKET_LEN 32768

typedef struct {
    DISPENV disp;
    DRAWENV draw;
    u_long  ot[OT_LEN];
    char    p[PACKET_LEN];
} DB;

DB db[2];
uint8_t db_active;
char *db_nextpri;
```

`graphic_init()`:

1. `ResetGraph(0)`.
2. `FntLoad(960, 0)` (fuente de `FntSort` para texto).
3. Configura `db[0].disp` (buffers 0,0) y `db[1].disp` (X=320,0), con sus `draw` (0,0 y
   X=0, Y=0 según el código), fondo negro `setRGB0(...,0,0,0)`, `isbg = 1`, `dtd = 1`.
4. `PutDrawEnv(&db[0].draw)`, limpia ambas OT (`ClearOTagR`).
5. `db_active = 0`, `db_nextpri = db[0].p`.

`graphic_display()` (se llama una vez por frame):

1. `DrawSync(0)` y `VSync(0)`.
2. `PutDrawEnv(&db[submitted].draw)` y `PutDispEnv(&db[next].disp)` (el draw env y el disp
   env apuntan a mitades coherentes).
3. `SetDispMask(1)`.
4. `DrawOTag(db[submitted].ot + (OT_LEN-1))` — dibuja la lista ordenada.
5. Alterna `db_active`, reinicia `db_nextpri` al inicio del paquete del nuevo buffer y
   limpia su OT.

Es un patrón de **double buffer** con un paquete de primitivas estático por buffer
(32 KB) y una OT de 256 entradas. No hay `malloc` por frame.

## 2. Orden de dibujo (niveles Z)

Niveles definidos en `graphics/graphic.h`. Cada primitiva se enlaza en la entrada `z` de
la OT (`addPrim(&ot[z], prim)`) y la OT se dibuja con `DrawOTag(ot + (OT_LEN-1))`; por
tanto, en la convención de PSn00bSDK, un índice Z menor se dibuja después (encima) que
uno mayor:

| Capa | Z | Notas |
|---|---:|---|
| `Z_ENEMY` | 12 | Enemigos. |
| `Z_MANY` | 8 | Jugador. |
| `Z_ENEMY_WEAPON` | 4 | Armas de enemigos. |
| `Z_WHIP` | 2 | Látigo (rectángulo). |
| `Z_BG_COL` | 32 | Relleno con tile de fondo. |
| `Z_BG_IMG` | 28 | Imágenes de fondo. |
| `Z_TL_SOLID` | 6 | Tiles con colisión. |
| `Z_TL_TRANS` | 17 | Tiles sin colisión (fondo). |
| `Z_DOOR` | 14 | Puertas. |
| `Z_MISC` | 16 | Objetos misc. |

Además:

- `render_rect()` usa z = 1 (UI). `render_sprt()` usa z = 0. `render_text()` recibe `z`.
- `graphic_fade_overlay()` inserta las capas en z = 0 (prioridad máxima, encima de todo).
- No hay z-buffer por píxel: el orden se resuelve solo por la entrada de la OT donde se
  enlaza cada primitiva (`addPrim(&ot[z], prim)`).
- Los valores concretos son los de la tabla; el código los usa tal cual al llamar a
  `render_poly_ft4_z`/`render_sprt_z`/`render_rect_z`.

## 3. Primitivas disponibles (`graphic.h`)

| Función | Primitiva | Descripción |
|---|---|---|
| `render_rect(x, y, w, h, r, g, b)` | `TILE` | Rectángulo sólido en z=1. |
| `render_rect_z(x, y, w, h, r, g, b, z)` | `TILE` | Rectángulo en la capa z. |
| `render_text(x, y, z, text)` | `FntSort` | Texto con la fuente de la consola (≈8 px por carácter). |
| `render_text_wave(x, y, z, text, phase)` | multi | Texto con onda vertical por carácter (`wave[16]`). |
| `render_sprt(tim, x, y, w, h, u, v, r, g, b)` | `SPRT` | Sprite rectangular en z=0. |
| `render_sprt_z(..., z)` | `SPRT` + `DR_TPAGE` | Sprite rectangular con UV y tpage. |
| `render_poly_ft4(tim, x, y, w, h, u, v, r, g, b, rotateu, rotatev)` | `POLY_FT4` | Cuadrilátero texturado, z=0. |
| `render_poly_ft4_z(..., z)` | `POLY_FT4` | Cuadrilátero texturado (tiles, fondos, sprites, puertas) con flip U/V opcional. |

Detalles:

- `new_primitive(z, size)` toma memoria del paquete del buffer activo, la enlaza en la OT
  en la entrada `z` (`addPrim`) y hace `assert` de no desbordar `PACKET_LEN`.
- `render_sprt_z`/`render_poly_ft4_z` añaden un `DR_TPAGE` (`getTPage(mode&3, 0, image_x,
  image_y)`) para fijar la página de textura. Si el TIM tiene CLUT (`mode & 0x8`), llaman
  a `setClut`.
- `render_poly_ft4_z` calcula `u_end = u + w - 1`, `v_end = v + h - 1` y ordena las 4 UV
  según `rotateu`/`rotatev` (inversión horizontal/vertical).
- `render_text_wave` dibuja carácter a carácter desplazando `y` con `wave[(phase + i*2)&15]`.
- No hay shaders ni filtrado; todo es texto/gouraud sin textura o texturado por píxel.

## 4. Fade a negro: `graphic_fade_overlay(level)`

- `level == 0`: no hace nada.
- `level >= GRAPHIC_FADE_BLACK (9)`: un `TILE` negro opaco 320×240 en z=0.
- `1..8`: apila `level` `TILE` negros **semitransparentes** (`setSemiTrans(tile, 1)`) a
  pantalla completa, cada uno reduce a la mitad la luz restante, y añade un `DR_TPAGE`
  para seleccionar el modo de mezcla promedio (`getTPage(0, 0, 0, 0)`).

`GRAPHIC_FADE_STEPS = 8`. Se usa en:

- `gameplay_render_room(..., fade_level, ...)`: llama a `graphic_fade_overlay(fade_level)`
  antes del escenario para que quede encima.
- Transiciones: `gameplay_fade_to_black()` recorre `level = 1..8` y presenta un frame con
  `GRAPHIC_FADE_BLACK` (negro total).
- Fade-in tras cargar sala: `level = 8..1` y un frame a 0.
- Muerte de Many: el fade crece con `death_timer` hasta negro.
- Game over: último frame negro antes de volver.

## 5. Composición de un frame de juego: `gameplay_render_room()`

Orden de llamadas (en `ui/gameplay.c`):

1. `graphic_fade_overlay(fade_level)` (capa de oscurecido).
2. Si Many no está en `DIED`: `level_update_camera(...)` con la posición de Many.
3. `level_get_camera_pos(&cam_x, &cam_y)`.
4. `level_render(level)`: fondos, tiles visibles, puertas.
5. `many_render_in_camera(cam_x, cam_y)`: látigo + sprite.
6. `level_manager_render_entities(...)`: objetos (y combate/lógica asociada) y enemigos;
   también efectos de impacto y flamas de muerte.
7. Prompt de NPC si corresponde y no hay banner ni fade.
8. Barra de vida/MP (`render_health_bar`) si no hay conversación activa.
9. Texto de depuración con coordenadas, nivel y sala (`X:`, `Y:`, `Level:`, `Room:`).
10. `event_banner_render()` si hay banner activo.
11. `graphic_display()`.

## 6. UI auxiliar

- `ui/frame.c::ui_frame_draw(x, y, w, h, r_bg, g_bg, b_bg)`: marco gótico — fondo interior
  de 2 px de margen, bordes exteriores de 2 px en dorado `(178,148,88)`, bisel interior
  oscuro arriba `(80,64,32)` y abajo `(40,32,16)`. Se usa en la pausa y en los banners.
- `graphics/door.c::door_render_instance`: sprites de puerta (ver
  [puertas-dinamicas.md](puertas-dinamicas.md)).
- `helpers/utils.c::interpolateColor(c1, c2, factor_q8)`: interpolación lineal de color en
  punto fijo Q8 (0..256), usada por el selector del menú.
- `render_health_bar` está en `gameplay/misc.c` (dibuja la barra con sprites de
  `MANYMISC.TIM`).

## 7. Resumen de convenciones

- Todo el dibujo se hace con primitivas de PSn00bSDK (`TILE`, `SPRT`, `POLY_FT4`, `DR_TPAGE`,
  texto con `FntSort`), sin librerías externas.
- Las posiciones en pantalla se obtienen restando la cámara (`world - cam`) en el momento
  de dibujar.
- Los colores `(128,128,128)` en `render_poly_ft4_z`/`render_sprt` significan "sin tinte"
  (el neutro de la mezcla).
