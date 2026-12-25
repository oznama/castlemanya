# NPCs, interacción y diálogos

Documenta cómo Many interactúa con NPCs (hoy Oziel e Iori), cómo se elige el diálogo, cómo
se inicia y lo que ocurre al terminar. Código: `gameplay/npc.c` / `npc.h`, `gameplay/oziel.c`,
`gameplay/iori.c`, `ui/event_banner.c` y `ui/gameplay.c`.

## 1. Modelo: NPCs dentro del array de enemigos

Los NPCs no tienen un sistema aparte: se representan como `Enemy` en `LEVEL_DATA.enemies`
para no duplicar posición/renderizado. `npc.h` documenta:

> En el MVP, los NPCs se consultan directamente desde el arreglo de enemigos de la habitación
> activa (`MAX_ROOM_ENEMIES = 12`), evitando estructuras duplicadas.

Campos de conversación de `Enemy`:

| Campo | Significado |
|---|---|
| `conversation_id` | ID de diálogo (`NPC_DIALOG_*`, 0 = ninguno). |
| `conversation_range_x` | Ancho de la zona de interacción hacia donde mira (por defecto 32). |
| `conversation_portrait_id` | Retrato a mostrar (`NPC_PORTRAIT_*`). |
| `conversation_trigger` | `ENEMY_CONVERSATION_MANUAL` (pulsar CRUZ) o `AUTO` (al estar en rango). |
| `conversation_start_state` | Estado del enemigo al iniciar la conversación. |
| `conversation_end_state` | Estado al terminar. |
| `conversation_repeatable` | Si tras terminar sigue teniendo `conversation_id`. |

Identificadores (`npc.h`):

- Retratos: `NPC_PORTRAIT_NONE = 0`, `MANY = 1`, `OZIEL = 2`, `IORI = 3`.
- Diálogos: `NPC_DIALOG_NONE = 0`, `NPC_DIALOG_OZIEL_01..05 = 1..5`,
  `NPC_DIALOG_IORI_INTRO = 6`.

## 2. Detección de NPC al alcance

### `npc_get_interaction_info(enemy, &dialog, &portrait)`

Devuelve 1 si el enemigo está `active` y `conversation_id != NPC_DIALOG_NONE`; escribe
diálogo y retrato.

### `npc_is_in_interaction_range(enemy, many_ptr, &dist_sq)`

- Centro de Many: `x + MANY_COLLISION_WIDTH/2`, `(y>>8) + MANY_COLLISION_HEIGHT/2`.
- Centro del NPC: `enemy->x + npc_w/2`, `enemy->y + npc_h/2` (con `col_w/col_h`, o 20×48 si
  son 0).
- Zona rectangular según la mirada (`direction`):
  - Mirando a la derecha: `[enemy->x + npc_w, + margin_x]`; a la izquierda:
    `[enemy->x - margin_x, enemy->x]`.
  - `margin_x = conversation_range_x` si > 0, si no `NPC_INTERACTION_MARGIN_X` (32).
  - Vertical: `[enemy->y - 24, enemy->y + npc_h + 24]` (`NPC_INTERACTION_MARGIN_Y`).
- Si Many está dentro, calcula `dist_sq = dx² + dy²`.

### `npc_find_interactable(enemies, count, many_ptr, out_target)`

- Recorre los enemigos; ignora inactivos y sin diálogo.
- **Selección de diálogo de Oziel** (`ENEMY_OZIEL` con `id == ENTITY_ID_L1_R3_OZIEL`):
  - Sin `LEVEL_PROGRESS_OZIEL_DIALOG_01_READ` → diálogo 1.
  - Sin `LEVEL_PROGRESS_OZIEL_DIALOG_03_READ` → diálogo 3 si `many_ptr->money >= 500`,
    si no diálogo 2.
  - Si `LEVEL_PROGRESS_IORI_HIDEOUT_DOOR` → diálogo 5; si no → diálogo 4.
- Si el NPC está en rango, se queda con el más cercano (`dist_sq` menor; empate = menor
  índice).
- Llena `NpcInteractTarget { enemy*, enemy_index, dialog_id, portrait_id, distance_sq }`.

### `npc_find_interactable_in_current_room(many_ptr, &target)`

Obtiene el array actual con `level_manager_get_current_enemies` y llama a
`npc_find_interactable`.

## 3. Indicación visual: `npc_render_prompt()`

Dibuja un icono de botón CRUZ centrado sobre la cabeza del NPC (culling de pantalla;
15×13 px; si no cabe arriba se coloca debajo; se acota en X a los márgenes).
`ui/gameplay.c` solo lo pasa a `gameplay_render_room` si hay objetivo y no hay banner/fade.

## 4. Inicio de conversación (bucle de gameplay)

En el bucle interno de `gameplay_main()` (si no hay abertura animando):

1. `npc_find_interactable_in_current_room(many_ptr, &prompt_target)`.
2. Si hay objetivo:
   - `auto_start = (conversation_trigger == ENEMY_CONVERSATION_AUTO)`.
   - Si `auto_start` o se pulsa `PAD_CROSS`:
     - Many pasa a `MANY_STATE_IDLE` y se orienta hacia el NPC.
     - `npc_start_conversation(&prompt_target)`.
     - Se consume `PAD_CROSS` en `pressed_buttons` y `held_buttons` de este frame (para que
       Many no salte ni el banner avance la primera línea en el mismo frame).
     - Se oculta el prompt.

### `npc_start_conversation(target)`

- Busca la definición del diálogo en `s_dialog_definitions` (tabla estática).
- Llama a `event_banner_start_conversation(dialog_id, lines, line_count)` (ver
  [banner-de-eventos.md](banner-de-eventos.md)).
- Si tiene éxito: `enemy->conversation_id = dialog_id` y
  `enemy->state = enemy->conversation_start_state`.
- Devuelve 0 si el diálogo no existe o el banner rechaza las líneas (texto demasiado largo).

## 5. Diálogos estáticos (`npc.c`)

`ConversationLine { speaker_name, portrait_id, text }`. Límites del banner:

- `CONVERSATION_MAX_LINES = 8`
- `CONVERSATION_MAX_LINE_LEN = 48` (texto)
- `CONVERSATION_MAX_SPEAKER_LEN = 20`

Definiciones (`s_dialog_definitions`):

| Diálogo | Hablantes | Líneas |
|---|---|---:|
| `NPC_DIALOG_OZIEL_01` | Oziel / Many | 8 |
| `NPC_DIALOG_OZIEL_02` | Oziel / Many | 3 |
| `NPC_DIALOG_OZIEL_03` | Many / Oziel | 7 |
| `NPC_DIALOG_OZIEL_04` | Oziel / Many | 3 |
| `NPC_DIALOG_OZIEL_05` | Oziel | 1 |
| `NPC_DIALOG_IORI_INTRO` | Many / Iori | 8 |

El texto de cada línea debe ser < 48 caracteres; `event_banner_start_conversation` rechaza
los diálogos con líneas que excedan los límites en vez de truncarlas.

## 6. Renderizado de retratos: `npc_render_portrait(portrait_id, x, y)`

- `NPC_PORTRAIT_MANY` → `many_render_face(x, y)`
- `NPC_PORTRAIT_OZIEL` → `oziel_render_face(x, y)`
- `NPC_PORTRAIT_IORI` → `iori_render_face(x, y)`

Los módulos del personaje son dueños de sus texturas; el banner solo pasa un ID de retrato,
no una textura ni un puntero temporal.

## 7. Mientras hay conversación

En `ui/gameplay.c`, la rama de **banner activo** tiene prioridad absoluta:

- Si el banner es una conversación: `many_update_idle_animation()` (Many queda quieto
  animándose en IDLE); el banner avanza de línea o se cierra con `PAD_CROSS`
  (`event_banner_update`).
- No se ejecuta el movimiento de Many, ni ataques, ni daño por contacto, ni pausa, ni
  transiciones, ni detección de NPCs.
- `gameplay_render_room` no dibuja la barra de vida mientras hay conversación
  (`!event_banner_get_conversation()`).
- Al cerrarse la conversación (`conversation_was_active && !event_banner_is_active()`), se
  llama a `npc_end_conversation(target.enemy)` con el objetivo que siga al alcance.

## 8. Fin de conversación: `npc_end_conversation(enemy)`

- Ignora si no hay `conversation_id`.
- `enemy->state = enemy->conversation_end_state`.
- Si es Oziel (`ENEMY_OZIEL && id == ENTITY_ID_L1_R3_OZIEL`) y el diálogo es 1..5: emite
  `GAME_EVENT_FACT_CONVERSATION_ACK(1, 3, conversation_id)`. El sistema de eventos marca
  los flags `LEVEL_PROGRESS_OZIEL_DIALOG_0N_READ` (y, para el diálogo 3, habilita la llave
  con `EVENT_RULE_L1_REVEAL_IORI_HIDEOUT_KEY`).
- Si `!conversation_repeatable`: `conversation_id = NPC_DIALOG_NONE` (no volverá a hablar).

## 9. Casos configurados

- **Oziel** (L1 R3): `ENEMY_OZIEL`, `id = ENTITY_ID_L1_R3_OZIEL`, `active = 0` inicial
  (la regla `EVENT_RULE_L1_SHOW_OZIEL` lo activa tras reconocer el mensaje de la abertura
  de Belmont), `conversation_trigger = MANUAL`, rango 32, estados `OZIEL_STATE_TALK` →
  `OZIEL_STATE_IDLE`, repetible. No inflige daño, no recibe golpes del látigo
  (`enemy_take_damage` y el golpe del látigo lo excluyen).
- **Iori** (L2 R6): `ENEMY_IORI`, `id = ENTITY_ID_L2_R6_IORI`, `progress_id =
  LEVEL_PROGRESS_IORI_DEFEATED`, `conversation_trigger = AUTO`, rango 96, estados
  `IORI_STATE_WAIT_DIALOG` → `IORI_STATE_THINKING`, no repetible. Al acercarse por primera
  vez, la conversación se inicia automáticamente.

## 10. Notas y límites

- El banner es de una sola conversación activa a la vez; su estado (`ActiveConversation`)
  guarda `lines` como puntero a los datos estáticos del módulo NPC.
- Oyentes de hechos y flags: el hecho `CONVERSATION_ACK` lo consume el sistema de eventos
  (ver [mecanismo-de-eventos.md](mecanismo-de-eventos.md)).
- Visibilidad de Oziel tras vencer a Iori: regla `EVENT_RULE_L2_IORI_DEFEATED` con acción
  `SET_ENTITY_VISIBILITY` sobre `ENTITY_ID_L1_R3_OZIEL` = 0.
