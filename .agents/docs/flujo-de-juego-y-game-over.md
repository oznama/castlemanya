# Flujo de juego: menú, partida nueva/continuar, pausa y game over

Explica los estados de juego entre `main.c`, `ui/menu.c`, `ui/pause_menu.c`,
`ui/gameplay.c` y la secuencia de muerte de Many.

## 1. Diagrama de estados

```
          ┌──────────────────────────────────────────┐
          │                 main()                   │
          │  for(;;) {                                │
          │    s = menu_display();                    │
          │    s == SETTINGS  → continue (menú)       │
          │    s == CONTINUE  → continue_progress()   │
          │    else           → reset_progress()      │  (INICIAR JUEGO)
          │    s = gameplay_main(&level, &room);      │
          │    if (s == GAMEOVER) game_over_display() │
          │    audio_stop_music();                    │
          │  }                                        │
          └──────────────────────────────────────────┘
```

### Menú principal: `menu_display()` (`ui/menu.c`)

- Carga el logo `\ASSETS\IMG\LOGO.TIM`.
- 3 opciones (`option_count = 3`): "INICIAR JUEGO" (0), "CONTINUAR" (1), "CONFIGURACION" (2).
- `input_read` infiere `pressed_buttons` para navegar (ARRIBA/ABAJO) y confirmar
  (CRUZ/START).
- El rectángulo selector tiene un color interpolado animado (Q8 ping-pong entre
  `(255,0,0)` y `(68,12,8)`).
- Mapeo de opción seleccionada:
  - 0 → `GAME_STATE_GAME`
  - 1 → `GAME_STATE_CONTINUE`
  - 2 → `GAME_STATE_SETTINGS` (en `main` no implementado: vuelve al menú).

## 2. Partida nueva y continuar

### `reset_progress(&level, &room)` (partida nueva)

```c
LevelProgress progress = {0};
*currentLevel = START_LEVEL;  // 1
*currentRoom  = START_ROOM;   // 1
many_reset_new_game();
level_manager_set_progress_state(&progress);
```

Reinicia el jugador (HP 70, MP 0, nivel 1, ATT 1, dinero 0, exp 0, sin reliquias) y borra
todos los flags de progreso.

### `continue_progress(&level, &room)` (CONTINUAR) — [todo]

```c
*currentLevel = 2;    // posición fija temporal
*currentRoom  = 1;
many_reset_spawn();     // limpia estado transitorio del jugador
many.hp = many.max_hp;
many.mp = many.max_mp;
```

Conserva nivel, experiencia, atributos y reliquias del singleton en memoria. **No** carga
una partida desde tarjeta de memoria (pendiente; ver
[sistema-de-guardado-y-progreso.md](sistema-de-guardado-y-progreso.md)).

## 3. Gameplay (`gameplay_main`)

Ver la descripción detallada del bucle en [arquitectura-general.md](arquitectura-general.md).
Puntos relevantes para el flujo:

- Al entrar, inicializa gráficos, input, audio, assets, puerta, misc, banner y eventos.
- Muestra la pantalla de carga al entrar a un nivel nuevo.
- Va cambiando de sala/nivel según `LevelTransitionResult` hasta que:
  - Many muere → devuelve `GAME_STATE_GAMEOVER`.
  - Ocurre un error de carga → sale del bucle y devuelve `GAME_STATE_GAME` (con la música
    detenida).
- Las salas se encadenan sin volver a `main`: `gameplay_main` mantiene `currentLevel` y
  `currentRoom` internamente, sincronizándolos con los punteros de entrada/salida.

## 4. Menú de pausa: `pause_menu_display()` (`ui/pause_menu.c`)

Se abre con `PAD_START` durante el juego (si no hay abertura animando y Many no está
muerto):

1. `audio_pause_music()` (en `gameplay.c`).
2. `pause_menu_display(many_ptr)`:
   - Loop hasta que se pulse START de nuevo.
   - Dibuja fondo oscuro, marco izquierdo con la cara de Many y su nombre/nivel, marco
     derecho con estadísticas:
     - `LEVEL n`
     - `HP actual/max`, `MP actual/max` (si `max_mp != 0`)
     - `STR n` o `STR n +10` si tiene Vampire Killer
     - Separador y `EXP`, `NEXT` (experiencia que falta para el siguiente nivel), `GOLD`.
   - `many_render_face(48, 58)` usa el retrato incbin.
3. `audio_resume_music()`.
4. vuelve al bucle de gameplay.

La pausa **no** modifica ni guarda estado; es solo una UI bloqueante. El bucle de gameplay
no procesa input/física durante la pausa (la pausa ocurre antes de actualizar a Many).

## 5. Muerte de Many y Game Over

### Inicio de la muerte

En `many_take_damage()`, si el daño recibido deja `hp <= 0`:

- Orienta a Many hacia la fuente.
- Prepara `death_x_velocity = DEATH_KNOCKBACK_SPEED (128)`,
  `death_lift_remaining = DEATH_INERTIAL_UP (48)`, `death_many_up = 1`, `grouded = 0`,
  `hp = 0`, estado `MANY_STATE_DIED`.

### Secuencia de muerte (`many_update_in_level`, rama `DIED`)

- Animación de muerte en bucle (frames 4..9 de `MANYDIE.TIM`).
- Fase de impulso hacia arriba (`death_many_up`): usa `level_resolve_entity_collision`
  para no atravesar techos; cuando se agota el ascenso, cambia a fase de caída.
- Caída con gravedad y un pequeño deslizamiento horizontal (`death_x_velocity`).
- Fade progresivo a negro (`graphic_fade_overlay`), negro total al final.
- Duración total: `DEATH_ANIMATION_TIME = 240` frames (≈4 s a 60 Hz).
- Devuelve `GAME_STATE_GAMEOVER` cuando `death_timer == DEATH_ANIMATION_TIME`.

El bucle de gameplay:

- En la rama de banner activo: si `many_ptr->current_state == MANY_STATE_DIED`, sigue
  llamando a `many_update_in_level(0, 0, ...)` para no detener la secuencia aunque haya un
  mensaje en pantalla; si devuelve GAMEOVER, sale con `result = GAME_STATE_GAMEOVER` y
  `level_finished = 1`.
- En la rama normal: tras `many_update_in_level`, si devuelve `GAME_STATE_GAMEOVER`, igual.
- Al salir por `level_finished`: presenta un último frame negro y rompe el bucle externo.
- Al salir del bucle externo: `audio_stop_music()` y devuelve el estado.

### Pantalla de Game Over: `game_over_display()` (`main.c`)

- Carga y valida `\ASSETS\IMG\GAMEOVER.TIM` (debe ser 16 bits).
- La dibuja en dos mitades (0..255 y 256..319 px) durante 300 frames (~5 s).
- Retorna al bucle de `main`, que vuelve a mostrar el menú principal.

## 6. Salida limpia de nivel

- Al cambiar de nivel/sala, `gameplay_main` aplica fade a negro, carga la nueva sala,
  hace fade-in y emite `GAME_EVENT_FACT_ROOM_ENTER`.
- En errores de carga (`enemy_system_init`, `level_manager_load_room`, `many_load_face`),
  imprime error, rompe el bucle y devuelve `GAME_STATE_GAME` (se vuelve al menú, con la
  música detenida).
