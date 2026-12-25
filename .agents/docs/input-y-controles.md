# Entrada y controles

Documenta cómo se leen los mandos de PS1 (`engine/input.c`) y qué hace cada botón en el
juego.

## 1. `engine/input.c` / `input.h`

### Inicialización: `input_init()`

Dentro de una sección crítica (`EnterCriticalSection`/`ExitCriticalSection`):

```c
InitPAD(pad_buffer[0], sizeof(pad_buffer[0]),
        pad_buffer[1], sizeof(pad_buffer[1]));
StartPAD();
ChangeClearPAD(0);
```

- Dos buffers de 34 bytes (`pad_buffer[2][34]`) para el puerto 1 y 2 (solo se usa el 0).
- `ChangeClearPAD(0)` evita que el BIOS limpie los datos al acabar cada lectura.
- Se llama en `menu_display()` y en `gameplay_main()`; el menú de pausa reutiliza la
  lectura del pad sin reinicializar.

### Lectura: `input_read(held, pressed, history[10])`

- `pad = (PADTYPE*)pad_buffer[0]`.
- Solo acepta si `pad->stat == 0` y el tipo es digital, analog stick o analog
  (`PAD_ID_DIGITAL`, `PAD_ID_ANALOG_STICK`, `PAD_ID_ANALOG`); si no, `buttons = 0`.
- `buttons = ~pad->btn` (los botones activos se marcan a 0 en `btn`, se invierte).
- `*held_buttons = buttons` (botones mantenidos).
- `*pressed_buttons = buttons & ~previous_buttons` (flanco de pulsación: solo el frame en
  que se presionó).
- Actualiza `previous_buttons = buttons`.
- **Historial** (`buttons_history[10]`): si hubo alguna pulsación este frame, desplaza el
  array y guarda `pressed_buttons` en `[0]`. Sirve para combos con secuencias temporales
  (p. ej. los combos de Many comentados como TODO en `many_action_attack`).

Nota: `input_read` mantiene un único `previous_buttons` estático; si se inicializa sin
reiniciar el estado entre menús, la primera lectura tras un cambio de pantalla podría
tener el estado anterior (se pasa un `buttons_history` local nuevo en cada bucle).

## 2. Botones usados en el juego

### Menú principal (`ui/menu.c`)

| Botón | Acción |
|---|---|
| ARRIBA / ABAJO | Mover la opción seleccionada. |
| CRUZ / START | Confirmar opción y volver al bucle de `main`. |

### Juego (`gameplay/many.c`, `ui/gameplay.c`)

| Botón | Acción |
|---|---|
| IZQUIERDA / DERECHA | Caminar/correr a 2 px/frame, cambiar de dirección. |
| CRUZ | Saltar (en suelo); doble salto (en aire, con reliquia `has_double_jump`); high jump (ABAJO + ARRIBA + CRUZ en suelo, con `has_high_jump`); bajar de plataforma one-way (ABAJO + CRUZ en suelo sobre plataforma one-way). |
| CUADRADO | Atacar con el látigo (`MANY_STATE_ATTACK`), o ataque agachado (`MANY_STATE_ATTACK_CROUNCH`) si está agachado o mantiene ABAJO en suelo. En el aire ataca con `ATTACK`; si aterriza durante el ataque continúa como `ATTACK_CROUNCH` sin cancelarse. La pulsación se guarda hasta 8 frames (`ATTACK_BUFFER_FRAMES`) para ejecutarse al recuperar el control. |
| ABAJO | Agacharse (`CROUNCH`) en suelo; ARMAR la ventana de high jump (`highjump_input_timer` = 20 frames). Manteniendo ABAJO + CUADRADO ataca agachado. |
| TRIÁNGULO | Backdash (esquiva) en suelo si no está bloqueado: 32 px en sentido contrario a la mirada. |
| START | Abrir/cerrar el menú de pausa. |
| CRUZ (contextual) | Cerrar banner de mensaje/avanzar línea de conversación; iniciar conversación con NPC manual; (en conversación, CRUZ avanza líneas). |

Notas:

- El estado del jugador está bloqueado (`many_is_state_locked`) durante `landing_timer`,
  `ATTACK`, `ATTACK_CROUNCH`, `HURT`, `BACKDASH` y `DIED`; mientras está bloqueado no se
  procesan nuevas acciones (salvo la propia animación/hurt/backdash), aunque una pulsación
  de ataque queda en buffer hasta `ATTACK_BUFFER_FRAMES` frames.
- Combos comentados como TODO en `many_action_attack`:
  - ABAJO → ADELANTE → CUADRADO (combo especial).
  - ATRÁS → ARRIBA → ADELANTE → CUADRADO (otro combo).
- La detección de NPC/cruz, transición de aberturas y pausa se hacen en `ui/gameplay.c`
  con `pressed_buttons` del frame.
- En conversación se consume `PAD_CROSS` al iniciar para que Many no salte ni el banner avance
  la primera línea en el mismo frame.

### Pausa (`ui/pause_menu.c`)

| Botón | Acción |
|---|---|
| START | Salir de la pausa y volver al juego. |

## 3. Flujo del input por frame en gameplay

En `ui/gameplay.c`, cada iteración del bucle interno:

1. `input_read(&held_buttons, &pressed_buttons, buttons_history)`.
2. Con el banner activo: `event_banner_update(pressed_buttons)`.
3. Sin banner:
   - START → pausa.
   - CRUZ → iniciar conversación con NPC manual (si hay).
   - `many_update_in_level(held_buttons, pressed_buttons, buttons_history, level)`.
4. `pressed_buttons`/`held_buttons` se modifican localmente al consumir CRUZ para el NPC.

`buttons_history[10]` se reinicia al cargar cada sala (`uint16_t buttons_history[10] = {0}`).
