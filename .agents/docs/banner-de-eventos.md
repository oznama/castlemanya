# Banner de eventos y avisos en pantalla

Explica el sistema de banners/mensajes de UI (`ui/event_banner.c` / `event_banner.h`): tipos,
ciclo de vida, animación de apertura, reconocimiento de mensajes de abertura, conversaciones
y renderizado.

## 1. Tipos (`EventBannerType`)

| Tipo | Uso | Comportamiento |
|---|---|---|
| `EVENT_BANNER_NONE` | Sin banner | — |
| `EVENT_BANNER_LEVEL_UP` | Subida de nivel | Texto con onda, temporizado. |
| `EVENT_BANNER_LIFE_UP` | Vida máxima +5 | Texto con onda, temporizado. |
| `EVENT_BANNER_RELIC` | Reliquia obtenida | Caja con título/subtítulo, temporizado. |
| `EVENT_BANNER_MESSAGE` | Mensaje de abertura | Caja centrada; se cierra con CRUZ; dispara ACK. |
| `EVENT_BANNER_CONVERSATION` | Diálogo de NPC | Caja superior con retrato, nombre y texto; avanza líneas con CRUZ. |

## 2. Estado estático

```c
typedef struct {
    EventBannerType type;
    uint16_t timer, duration;
    char title[32], subtitle[32];
    uint8_t active, open_elapsed;
    uint8_t source_level, source_room;
    uint16_t source_opening_id;
    uint8_t ack_pending;
    uint16_t last_ack_id;
} EventBannerState;
```

- `open_elapsed` (0..`BANNER_ANIM_STEPS` = 6) controla la animación de apertura y define
  cuándo un mensaje se considera "completamente abierto".
- `source_level/room/opening_id` identifican la abertura que originó un mensaje.
- `ack_pending` / `last_ack_id` guardan el último reconocimiento para
  `event_banner_check_message_acknowledged()`.

Estado de conversación aparte: `ActiveConversation s_conv`:

```c
typedef struct {
    uint16_t dialog_id;
    uint8_t current_line, line_count, portrait_id;
    char speaker_name[20];
    char current_text[48];
    const ConversationLine *lines; // apunta a datos estáticos del módulo NPC
} ActiveConversation;
```

## 3. Ciclo de vida y API

| Función | Uso |
|---|---|
| `event_banner_init()` | Reinicia todo el estado (se llama al iniciar `gameplay_main`). |
| `event_banner_set_ack_callback(cb)` | Callback opcional `(level, room, opening_id)` al reconocer un mensaje. |
| `event_banner_trigger(type, title, subtitle, duration_frames)` | Banner genérico; duración por defecto 60 si es 0. |
| `event_banner_trigger_opening_message(msg, level, room, opening_id)` | Banner `MESSAGE` asociado a una abertura. |
| `event_banner_start_conversation(dialog_id, lines, line_count)` | Inicia conversación validando límites. |
| `event_banner_get_conversation()` | Devuelve `&s_conv` si hay conversación activa, si no `NULL`. |
| `event_banner_is_active()` | 1 si hay banner. |
| `event_banner_update(pressed_buttons)` | Avanza el banner con la entrada del frame. |
| `event_banner_render()` | Dibuja el banner activo. |
| `event_banner_get_relic_name(type)` | Nombre legible de una reliquia. |
| `event_banner_check_message_acknowledged(&opening_id)` | Devuelve 1 una vez si hubo un ACK pendiente. |

## 4. Actualización: `event_banner_update(pressed_buttons)`

### Conversación

- Incrementa `open_elapsed` hasta 6.
- Con `PAD_CROSS`:
  - Si hay más líneas (`current_line + 1 < line_count`), avanza y copia la nueva línea a
    `s_conv` y al título/subtítulo del banner.
  - Si era la última, cierra: `active = 0`, `type = NONE`, limpia `s_conv`.
- La conversación **no** tiene temporizador: solo termina con CRUZ en la última línea.

### Mensaje (`EVENT_BANNER_MESSAGE`)

- Con `PAD_CROSS`:
  - `was_fully_open = (open_elapsed >= BANNER_ANIM_STEPS)`.
  - Guarda origen, cierra el banner y limpia origen.
  - **Solo si estaba completamente abierto y `source_opening_id != 0`**:
    - `ack_pending = 1`, `last_ack_id = id`.
    - Llama al callback de ACK si existe.
    - Emite `GAME_EVENT_FACT_OPENING_MESSAGE_ACK(level, room, id)` al sistema de eventos.
- Si no se pulsa CRUZ, incrementa `open_elapsed` hasta 6.
- Consecuencia: cerrar antes de que termine de abrirse **no** registra lectura válida.

### Resto (LEVEL_UP, LIFE_UP, RELIC)

- `timer--` cada frame; al llegar a 0 cierra (`active = 0`, `type = NONE`).
- Si `timer` ya era 0, cierra.

## 5. Render: `event_banner_render()`

Se llama desde `gameplay_render_room` al final, cuando `event_banner_is_active()`.

### LEVEL_UP / LIFE_UP

`render_text_wave(x centrada, 116, 0, title, phase = duration - timer)`: dibuja cada
carácter con un desplazamiento vertical ondulante (tabla `wave[16]`).

### MESSAGE / RELIC (caja centrada)

- Tamaño objetivo 230×46; animación de apertura/cierre escalando `current_w/h` según
  `elapsed` (0..6) o `timer` (cierre).
- Caja centrada en X, en `y = 92`.
- Marco con `ui_frame_draw(box_x, box_y, w, h, 16, 18, 36)` (paleta gótica: fondo oscuro,
  borde dorado).
- Cuando el ancho supera 3/4 del objetivo dibuja título y subtítulo centrados (cada carácter
  mide ~8 px) y, para `MESSAGE`, el icono de avance (`misc_render_icon(..., 112, 144, 9, 9)`).
- Para `MESSAGE`, `elapsed = open_elapsed` (no usa temporizador; permanece hasta CRUZ).

### CONVERSATION (caja superior)

- Tamaño objetivo 296×72, centrada arriba (`box_y = 10 + ...`), con animación de apertura
  (`open_elapsed`).
- Retrato: si `portrait_id != 0`, reserva 64×64 en la izquierda con bisel oscuro y llama a
  `npc_render_portrait(portrait_id, portrait_x, portrait_y)`. El área de texto empieza a la
  derecha del retrato.
- Nombre del hablante en `box_y + 8` y una línea de acento dorada debajo.
- Texto dividido en dos filas por `split_text_rows()` (corta en el último espacio antes del
  máximo de caracteres permitido por el ancho; si no hay espacio, corta en el máximo) y se
  dibuja en `box_y + 24` y `box_y + 38`.
- Icono de avance/cierre a la derecha abajo.

## 6. Nombres de reliquias

`event_banner_get_relic_name(relic_type)`:

| Tipo | Nombre |
|---|---|
| `RELIC_VAMPIRE_KILLER` | `"VAMPIRE KILLER"` |
| `RELIC_DOBLE_JUMP` | `"DOBLE SALTO"` |
| `RELIC_CROSS` | `"CRUZ BENDITA"` |
| `RELIC_TAROT_CARD` | `"CARTAS DEL TAROT"` |
| `RELIC_HIGH_JUMP` | `"SUPER SALTO"` |
| `RELIC_IORI_HIDEOUT_KEY` | `"LLAVE GUARIDA DEL LOCO"` |
| Otro | `"ANCIENT RELIC"` |

## 7. Quién dispara cada banner

| Origen | Banner |
|---|---|
| `many_collect_relic` | `EVENT_BANNER_RELIC` ("RELIQUIA OBTENIDA" + nombre, 120 frames). |
| `many_collect_misc` (`MISC_LIFEUP`) | `EVENT_BANNER_LIFE_UP` ("LIFE UP!", 90 frames). |
| `many_add_exp` (subir nivel) | `EVENT_BANNER_LEVEL_UP` ("LEVEL UP!", 90 frames). |
| `gameplay_main` (zona de abertura con mensaje) | `EVENT_BANNER_MESSAGE` vía `event_banner_trigger_opening_message`. |
| `npc_start_conversation` | `EVENT_BANNER_CONVERSATION`. |

## 8. Prioridad en el bucle de gameplay

Cuando `event_banner_is_active()`:

- Se procesa únicamente el banner (y la animación idle de Many si es conversación, o la
  secuencia de muerte de Many si murió).
- No hay física de Many, transiciones, pausa ni NPCs.
- Si el banner es de mensaje/relic/level up, Many queda congelado igualmente mientras dura
  (estilo pausa SotN), pero el render de entidades en `level_manager_render_entities` solo
  dibuja sin actualizar física/combate cuando hay banner activo.

## 9. Integración con eventos

- El ACK de mensaje de abertura (`GAME_EVENT_FACT_OPENING_MESSAGE_ACK`) se emite en
  `event_banner_update` al cerrar con CRUZ, con `level/room/opening_id` de origen.
- Las conversaciones no emiten hechos en el banner: el hecho `CONVERSATION_ACK` lo emite
  `npc_end_conversation` al detectar el cierre de la conversación.
