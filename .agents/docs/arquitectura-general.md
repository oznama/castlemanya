# Arquitectura general y flujo de arranque

Este documento explica cómo arranca el juego, qué máquina de estados lo gobierna, cómo se
organizan los módulos y cómo se relacionan entre sí.

## 1. Punto de entrada: `main.c`

`main()` tiene esta secuencia:

1. **Semilla aleatoria** con la dirección de una variable local (`srand`).
2. `currentLevel = START_LEVEL` (1), `currentRoom = START_ROOM` (1).
3. `many_reset_new_game()` como respaldo para CONTINUE cuando aún no hay partida cargada.
4. Bucle infinito de estados:
   - `currentState = menu_display()`
   - `GAME_STATE_SETTINGS`: sin implementar, vuelve al menú (`continue`).
   - `GAME_STATE_CONTINUE`: llama a `continue_progress(&currentLevel, &currentRoom)` y pasa a
     `GAME_STATE_GAME`.
   - Cualquier otra opción (elegir "INICIAR JUEGO"): `reset_progress(...)` y
     `GAME_STATE_GAME`.
   - `currentState = gameplay_main(&currentLevel, &currentRoom)`.
   - Si termina en `GAME_STATE_GAMEOVER`, muestra `game_over_display()`.
   - `audio_stop_music()` para que la música no siga al volver al menú.

Observación: `audio_init()` está comentado en `main()`. El audio se inicializa dentro de
`gameplay_main()` (la función es idempotente).

### `continue_progress()` — [todo]

`continue_progress` conserva nivel, experiencia, atributos y reliquias en memoria, pero
**fija `currentLevel = 2` y `currentRoom = 1`** como posición temporal (el cargador real de
partida es un TODO del plan de guardado). Sí reinicia el estado transitorio del jugador con
`many_reset_spawn()` y restaura HP/MP a sus máximos.

### `reset_progress()`

Crea un `LevelProgress progress = {0}` (todo ceros), lo aplica con
`level_manager_set_progress_state(&progress)` y llama a `many_reset_new_game()` para
reiniciar el jugador, además de fijar nivel/sala iniciales.

### `game_over_display()`

Carga la imagen `\ASSETS\IMG\GAMEOVER.TIM`, valida que sea de 16 bits (`mode & 3 == 2`),
la parte en dos dibujos (256+64 px, porque la imagen de 320 px cruza el límite de página)
durante `GAME_OVER_DURATION_FRAMES` (300 frames ≈ 5 s a 60 Hz) y retorna.

## 2. Máquina de estados: `GameState`

Definida en `engine/game_state.h`:

```c
typedef enum {
    GAME_STATE_MENU,
    GAME_STATE_GAME,
    GAME_STATE_CONTINUE,
    GAME_STATE_SETTINGS,
    GAME_STATE_GAMEOVER
} GameState;
```

- Lo devuelve `menu_display()` (`GAME_STATE_GAME`, `GAME_STATE_CONTINUE` o
  `GAME_STATE_SETTINGS`).
- `gameplay_main()` devuelve `GAME_STATE_GAMEOVER` si Many muere, o `GAME_STATE_GAME` en
  cualquier otro caso.
- `many_update_in_level()` devuelve `GAME_STATE_GAMEOVER` exactamente cuando termina la
  secuencia de muerte (`death_timer == DEATH_ANIMATION_TIME`).
- `pause_menu_display()` no cambia el estado global; solo bloquea el bucle de gameplay.

## 3. Mapa de módulos

| Módulo | Archivos | Responsabilidad |
|---|---|---|
| Raíz | `main.c` | Arranque, bucle menú ↔ juego, game over. |
| `engine/` | `input.c`, `audio.c`, `cd_loader.c`, `loader.c`, `game_state.h` | Entrada del pad, audio (SPU + XA), lectura del CD, pantalla de carga, enum de estado. |
| `gameplay/` | `many.c`, `misc.c`, `enemy.c`, `ground_enemy.c`, `bat.c`, `zombie.c`, `flying_demon.c`, `iori.c`, `oziel.c`, `npc.c`, `event_system.c` | Jugador, objetos, enemigos, NPCs y sistema de eventos. |
| `graphics/` | `graphic.c`, `animation.c`, `door.c`, `sprite.h` | Primitivas GPU, doble buffer, fade, animación, puertas. |
| `helpers/` | `collisions.c` (inline), `utils.c`, `level/level_manager.c`, `level/level_generator.c`, `level/level_progress.h` | Colisiones AABB, dinero aleatorio, gestión de niveles/salas/progreso y tilemap. |
| `ui/` | `menu.c`, `gameplay.c`, `pause_menu.c`, `event_banner.c`, `frame.c` | Menú, bucle de juego, pausa, banner de mensajes y marco UI. |
| `world/` | `level_config.c/.h`, `levelNN_data.c`, `level01.c`, `level02.c`, `level07.c`, `levelNN.h` | Registro de niveles, datos immutables, builders de geometría. |

## 4. Bucle de juego por sala (`ui/gameplay.c`)

`gameplay_main()` inicializa gráficos, invalida la caché de texturas, inicializa input,
audio, assets de Many, puerta, misc, banner y sistema de eventos, y registra el manejador
de acciones `on_event_system_action`.

Luego, **un ciclo externo por sala/nivel**:

1. Si cambió el nivel, muestra la pantalla de carga (`loader_show()`).
2. Pausa la música antes de cargar recursos (`audio_pause_music()`).
3. `enemy_system_init(level, room)` carga los TIM de los enemigos que aparecen en la sala.
4. `level_manager_load_room(level, room)` copia la config de sala, aplica progreso, valida
   IDs, carga tileset/fondos si cambió de nivel, genera el tilemap base (`level_generate_base`),
   ejecuta el builder procedural (`level_draw`), asigna fondos y configura puertas de
   entrada/salida.
5. Carga el retrato de Many (`many_load_face()`).
6. Selecciona la música del nivel/sala (`audio_set_level_music`) y la reanuda
   (`audio_resume_music`).
7. Coloca a Many con `level_manager_spawn_player(...)`.
8. Si venía de una transición con fade, presenta el fade-in.
9. Emite el hecho `GAME_EVENT_FACT_ROOM_ENTER` al sistema de eventos.
10. Entra al **bucle interno por frame** (ver abajo).

### Bucle interno (por frame)

En cada iteración:

1. `audio_ensure_music()` (reanuda el XA si una lectura de CD lo interrumpió).
2. `input_read(&held_buttons, &pressed_buttons, buttons_history)`.
3. **Si hay banner activo** (prioridad máxima): si es conversación, actualiza animación idle
   de Many; si Many está muerto, avanza la secuencia de muerte; actualiza el banner; si
   termina una conversación, limpia el estado del NPC (`npc_end_conversation`); renderiza
   la sala y continúa (sin física ni transiciones).
4. **Si hay muerte de jefe activa** (`level_manager_is_boss_death_active()`): bloquea a
   Many (pasa a IDLE una vez), anima idle, renderiza y continúa.
5. Actualiza aberturas (`level_manager_update_opening_activations`): devuelve si una
   abertura está animando y, si Many entra en una zona de activación con mensaje, devuelve
   el texto y el ID de la abertura; se muestra con `event_banner_trigger_opening_message`.
6. Si se pulsa START (y no hay abertura animando ni Many muerto): pausa música, abre el
   menú de pausa (`pause_menu_display`), reanuda música y continúa.
7. Detección de NPC interactuable al alcance (`npc_find_interactable_in_current_room`):
   - Si el NPC es de disparo automático (`ENEMY_CONVERSATION_AUTO`) o se pulsa CRUZ, inicia
     la conversación (`npc_start_conversation`), orienta a Many y consume el botón CRUZ.
8. Si no hay banner: actualiza a Many (`many_update_in_level`). Si devuelve
   `GAME_STATE_GAMEOVER`, marca `level_finished` y sale del bucle.
9. Evalúa transiciones (`level_manager_check_transitions`). Si `triggered`, sale del bucle
   interno.
10. Renderiza la sala (`gameplay_render_room`).

### Al salir del bucle interno

- Sincroniza `*currentLevel_inout` y `*currentRoom_inout`.
- Si `level_finished` (muerte), presenta un último frame negro y retorna `GAME_STATE_GAMEOVER`.
- Si hubo transición por puerta, ejecuta la animación automática
  `level_manager_play_door_transition`.
- Hace fade a negro (`gameplay_fade_to_black`), marca `fade_in_pending = 1` y actualiza
  nivel/sala/spawn con el resultado de la transición para el siguiente ciclo.
- Al abandonar el bucle externo, `audio_stop_music()`.

## 5. Dependencias entre módulos

```
world/levelNN_data.c ── const LEVEL_WORLD
        │
        ▼
world/level_config.c (LEVELS_INFO[8])
        │
        ▼
helpers/level/level_manager.c  ◄── level_progress.h (bitset)
        │        │        │
        │        │        └──► gameplay/event_system.c (consulta/aplica acciones)
        │        └──► world/level0N.c (builders)
        └──► level_generator.c (tiles/colisión/render)
gameplay/many.c ◄── graphics/, helpers/level/
gameplay/enemy.c ──► bat/zombie/ground_enemy/flying_demon/iori/oziel
gameplay/npc.c ──► oziel/iori/many/misc/event_banner/event_system
ui/gameplay.c ──► todo lo anterior
ui/event_banner.c ──► event_system (hecho de reconocimiento de mensaje)
```

Reglas prácticas que se observan en el código:

- Los módulos de `gameplay/` no dibujan la UI de estado; usan `event_banner` para avisos
  (reliquia, level up, life up) y `audio` para sonidos.
- `event_system` no conoce directamente a `level_manager`: usa funciones débiles
  (`__attribute__((weak))`) o manejadores inyectados para consultar/escribir flags de
  progreso y ejecutar acciones.
- `level_manager` es el único dueño del `DynamicLevel` actual (`s_current_level`) y de la
  copia runtime de la sala (`s_current_room_data`).
