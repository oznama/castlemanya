# Jugador Many: estados, movimiento, combate y progresión

Documenta el controlador de Many (`gameplay/many.c` / `many.h`), su máquina de estados,
física en punto fijo, ataques, daño recibido, recolección de objetos y progresión.

## 1. Estado y constantes

`MANY_OBJECT` (singleton global `many` en `many.c`, accesible con `many_get_instance()`):

- `max_hp, hp` (`uint16_t`), `max_mp, mp, level` (`uint8_t`), `money, exp, att` (`int`).
- `x` (px, entero), `y` (px en **punto fijo Q8**: `y >> 8` da la coordenada real).
- `direction` (0 izquierda, 1 derecha), `grouded` (en suelo), `can_double_jump`.
- `r,g,b` tinte del sprite, `current_state` (`ManyState`), `reliq` (`MANY_RELIQ`),
  `anim[11]` un `SPRITE_OBJECT` por estado.

Constantes de movimiento (`many.c`):

| Constante | Valor |
|---|---|
| `MOVE_SPEED` | 2 px/frame |
| `FIXED_SHIFT` | 8 (Q8) |
| `JUMP_SPEED` | 9 px/frame (inicial) |
| `GRAVITY` | 0.5 px/frame² (`FIXED_ONE/2`) |
| `HIGHJUMP_SPEED` | 19.6 px/frame (`196*256/10`) |
| `HIGHJUMP_INPUT_WINDOW` | 20 frames tras pulsar ABAJO |
| `BACKDASH_DISTANCE` | `2 * MANY_COLLISION_WIDTH` = 32 px |
| `HURT_KNOCKBACK_FRAMES` | 16 |
| `RECOVERY_TIMER` | 6 |
| `ATTACK_BUFFER_FRAMES` | 8 (buffer de pulsación de CUADRADO) |
| `MANY_COLLISION_WIDTH/HEIGHT` | 16 / 48 |
| `DEATH_ANIMATION_TIME` | 240 frames |
| `DEATH_KNOCKBACK_SPEED` | 128, `DEATH_INERTIAL_UP` | 48 |

Valores iniciales (`many_reset_new_game`): HP 70, MP 0, nivel 1, ATT 1, dinero 0, exp 0,
posición `(MANY_INITIAL_X=10, MANY_INITIAL_Y=240-48-50=142)`, dirección derecha.

## 2. Estados (`ManyState`)

`IDLE`, `RUN`, `ATTACK`, `ATTACK_CROUNCH`, `JUMP`, `FALL`, `CROUNCH`, `HURT`, `BACKDASH`,
`HIGHJUMP`, `DIED`.

`many_change_state(new_state)` ignora si es el mismo estado; si cambia, reinicia el
`current_frame`, `anim_timer` y `anim_dir` de la animación del nuevo estado (usando
`many.anim[new_state]`, con tamaño, UV, total de frames y velocidad configurados en la tabla
inicial).

`many_is_state_locked()` devuelve 1 si:
- hay `landing_timer > 0`, o
- el estado es `ATTACK`, `ATTACK_CROUNCH`, `HURT`, `BACKDASH` o `DIED`.

Mientras está bloqueado no se aceptan acciones nuevas (ataque, movimiento, salto, backdash,
agacharse, high-jump).

## 3. Actualización por frame: `many_update_in_level()`

Firma: `GameState many_update_in_level(held, pressed, history[10], dynamic_level_ptr)`.
Devuelve `GAME_STATE_GAMEOVER` al terminar la secuencia de muerte, `GAME_STATE_GAME` en
cualquier otro caso.

### Rama de muerte

Si `current_state == MANY_STATE_DIED`:

- Avanza la animación de muerte (frames 0..9 en bucle desde el frame 4).
- Física simplificada: primero un salto/impulso hacia arriba (`death_many_up`, con
  `death_lift_remaining` decrementando según lo que realmente subió respetando el techo), luego
  caída con gravedad (`death_timer`, aplica `y` cada 6 frames) mediante
  `level_resolve_entity_collision` (o movimiento directo si no hay nivel).
- Aplica `graphic_fade_overlay` progresivamente hasta `GRAPHIC_FADE_BLACK` a lo largo de
  `DEATH_ANIMATION_TIME` frames.
- Deslizamiento horizontal con `death_x_velocity`.
- Devuelve `GAME_STATE_GAMEOVER` cuando `death_timer == DEATH_ANIMATION_TIME`.

### Rama normal

0. Si no hay `level` (`dynamic_level_ptr == NULL`), no hace nada y devuelve `GAME_STATE_GAME`.
1. **Bajar de plataforma one-way**: si no está bloqueado, en suelo, se mantiene ABAJO y se
   pulsa CRUZ, busca una fila de soporte `TILE_COLL_ONEWAY` (`many_oneway_support_row`); si
   existe, la guarda como `drop_through_row`, marca no-en-suelo y `y_velocity = 0`.
2. **Acciones si no está bloqueado**:
   - **High jump**: si tiene reliquia `has_high_jump`, `highjump_input_timer > 0`, mantiene
     ARRIBA y pulsa CRUZ en suelo. El timer se arma con 20 frames al pulsar ABAJO.
   - **Ataque**: `many_action_attack` — con CUADRADO pasa a `ATTACK` (o `ATTACK_CROUNCH` si
     está agachado/en suelo manteniendo ABAJO). La pulsación se guarda en `attack_buffer_timer`
     (`ATTACK_BUFFER_FRAMES` = 8) para no perderla durante recuperaciones cortas: si Many
     recupera el control dentro de esa ventana, el ataque se ejecuta igualmente. En el aire
     el ataque es siempre `ATTACK`. Hay entradas comentadas como TODO para combos (cuarto
     círculo, back + up + forward + cuadrado).
   - **Agacharse**: `many_move_crouch` — en suelo con ABAJO pasa a `CROUNCH`; al soltar y
     hay dirección pasa a `RUN`, si no a `IDLE`.
   - **Backdash**: si no está agachado, en suelo, sin highjump ni backdash activo y pulsa
     TRIÁNGULO → `BACKDASH` durante `BACKDASH_DISTANCE` px en sentido opuesto a la mirada.
3. **Movimiento horizontal**:
   - Agachado: `x_velocity = 0`.
   - Estado `HURT`: conserva la inercia del knockback (`vx = x_velocity`).
   - Backdash: `vx = backdash_direction * min(backdash_remaining, RECOVERY_TIMER)`.
   - Si no está bloqueado: izquierda/derecha a `MOVE_SPEED`, cambia dirección y, en suelo,
     pasa a `RUN`; si no se pulsa nada y está en suelo (salvo ataque) → `IDLE`.
4. **Salto** (si no está bloqueado, sin drop-through ni backdash, pulsa CRUZ):
   - Con high jump pedido → `HIGHJUMP`, `y_velocity = -HIGHJUMP_SPEED`, `can_double_jump =
     rela.has_double_jump`.
   - En suelo → `JUMP`, `y_velocity = -JUMP_SPEED`, igual.
   - En aire con `can_double_jump` → segundo salto (`JUMP`), `can_double_jump = 0`.
5. **En el aire** (no en suelo):
   - Mantiene control aéreo: si hay entrada horizontal, actualiza `x_velocity`.
   - Aplica gravedad `y_velocity += GRAVITY`.
   - Si cae (`y_velocity > 0`) y no está en ataque/HURT/backdash → `FALL`.
6. **Colisiones**: llama a `level_resolve_entity_collision` con `vx`, `vy = y_velocity >> 8`,
   ancho/alto de colisión y `drop_through_row` como fila one-way ignorada. Actualiza el
   backdash según el movimiento horizontal real (`moved_x`). Si la bajada de plataforma ya
   pasó el borde (`y + h > row*16 + 4`), limpia `drop_through_row`.
7. **Escaleras**: consulta `level_get_stair_surface_y`; si los pies están cerca de la rampa
   (±10 px) y está en suelo/cayendo, encaja exactamente a `stair_y - h`.
8. **Asignación de posición** (`many.x = current_x`, `many.y = current_y << 8`).
9. **Si tocó suelo** (`is_grounded`):
   - Anula velocidades, `grouded = 1`.
   - **Aterrizaje real**: si no estaba en suelo, no estaba sobre escalera y venía con caída
     significativa (`y_velocity_before > GRAVITY*3`):
     - Si estaba en `ATTACK` (ataque aéreo en curso) se convierte de forma fluida en
       `ATTACK_CROUNCH` conservando fotograma y timer (`many_change_state_keep_anim`), sin
       `landing_timer`, y suena `AUDIO_SFX_LAND`. El ataque no se cancela al tocar suelo.
     - Si estaba en `HURT` o `ATTACK_CROUNCH` no se cambia el estado ni se arma
       `landing_timer`.
     - En el resto de casos: `landing_timer = RECOVERY_TIMER`, `landed_this_frame = 1`,
       estado `CROUNCH` y SFX `AUDIO_SFX_LAND`.
   - Restaura `can_double_jump = has_double_jump` (recarga el doble salto).
   - Si no está en ataque/agachado/backdash: con dirección → `RUN`, si no → `IDLE`.
   - Si no tocó suelo y está en suelo previo: actualiza `grouded = 0` y animación de salto.
10. **Ataque**: cuando la animación del ataque termina (`update_animation` devuelve 1),
    durante 6 frames de recuperación (`RECOVERY_TIMER`) y luego vuelve a `IDLE`/cae.
11. **HURT**: `hurt_timer` cuenta atrás hasta volver a `IDLE`/`FALL`.
12. **SFX del látigo**: se dispara una sola vez por ataque (`lash_sfx_played`) cuando el
    látigo entra en ventana activa; se reinicia al salir del ataque.
13. **Animación** del estado actual con `update_animation(&many.anim[state])`.
14. Devuelve `GAME_STATE_GAME`.

## 4. Ataque de látigo

- **Ventana activa**: en `ATTACK`/`ATTACK_CROUNCH` cuando `anim[state].current_frame >= 2`.
- **`many_get_whip_hitbox(&x,&y,&w,&h)`**:
  - `origin_x = many.x + MANY_COLLISION_WIDTH + facing*8` (facing ±1).
  - `segment_x`: hacia la derecha `origin_x + 16`; hacia la izquierda
    `origin_x - (vk ? 94 : 78)`.
  - Ancho `segment_w = vk ? 64 : 48`; alto 8.
  - `segment_y = player_y + 8` de pie, `+ 20` agachado.
  - `vk = has_vampire_killer` (látigo más largo y ancho).
- **Renderer**: `many_draw_whip()` dibuja un rectángulo (no sprite) cuando el frame ≥ 2:
  azul-tenue `(69,40,60)` normal, claro `(205,205,205)` con Vampire Killer.
- **Daño**: `many.att + (has_vampire_killer ? 10 : 0)`.
- **SFX**: `audio_play_sfx(AUDIO_SFX_LASH)` una vez por ataque, desde la actualización (no
  desde el render).

## 5. Recibir daño

La geometría activa del látigo se calcula una sola vez en `many_whip_active_rect()` y la
comparten `many_draw_whip()` (render) y `many_get_whip_hitbox()` (combate).

### Hurtbox: `many_get_hurtbox()`

Devuelve 0 si el jugador está muerto (`hp == 0`), en `HURT` o con `invulnerable_timer > 0`.
Si no:
- Ancho 14 centrado (`offset_x = (16-14)/2 = 1`).
- Agachado (`CROUNCH`/`ATTACK_CROUNCH`): alto 24, pegado a los pies (`y + 48 - 24`).
- Resto de estados: alto 44, pegado a los pies (`y + 4`).

### `many_take_damage(many_ptr, damage, source_x)`

- Rechaza si `hp == 0`, `invulnerable_timer > 0` o estado `HURT`.
- Si `hp > damage`: resta HP; activa `HURT`; SFX `AUDIO_SFX_SCREAM`; `hurt_timer = 16`,
  `invulnerable_timer = 46` (~1 s con parpadeo); knockback horizontal `±2` en sentido
  opuesto a la fuente y `y_velocity = -4` (impulso vertical); orienta a Many hacia la
  fuente; `grouded = 0`.
- Si `hp <= damage`: muerte. Orienta a Many hacia la fuente, prepara la secuencia de muerte
  (`death_x_velocity = 128`, `death_lift_remaining = 48`, `death_many_up = 1`,
  `grouded = 0`, `hp = 0`, estado `DIED`).

El receptor de daño (bucle de entidades en `level_manager_render_entities`) comprueba
`many_get_hurtbox()` una vez por frame; tras el primer golpe válido marca
`many_can_take_damage = 0` en ese frame para evitar multi-golpes simultáneos.

## 6. Recolección de objetos y reliquias

`level_manager_render_entities()` evalúa la caja de pies de Many
(`x`, `(y>>8) + 48 - 16`, 16×16) contra cada objeto activo.

- **Reliquias** (`type < MISC_CANDLE`): `relic_render_in_camera()` devuelve si fue tocada;
  entonces:
  - `many_collect_relic(many, type)`: SFX `AUDIO_SFX_LIFEUP`, aplica la habilidad y muestra
    el banner `EVENT_BANNER_RELIC` con el nombre (`event_banner_get_relic_name`).
  - Si `progress_id != 0`, `level_manager_progress_set(progress_id)`.
  - Emite `GAME_EVENT_FACT_ITEM_COLLECTED` con `misc->id`.
- **Otros misc** (`>= MISC_CANDLE`, p. ej. velas, dinero, life up, poción):
  - `misc_update()` (física de caída/animación).
  - **Vela golpeada por el látigo** (`MISC_CANDLE` + `whip_active` + colisión): efecto de
    impacto, `drop_money()` (ver `helpers/utils.c`: 100 al 2 %, 50 al 10 %, 10 al 40 %); si
    cae dinero convierte la vela en `MISC_CASH` con color según valor, `falling = 1`, SFX
    `AUDIO_SFX_BAG_DROP`; si no cae dinero, `active = 0`.
  - **Objeto tocado**: `active = 0`, `many_collect_misc(many, type, value)`:
    - `MISC_CASH` (8): suma dinero, SFX `AUDIO_SFX_MONEY_PICKUP`.
    - `MISC_LIFEUP` (9): `max_hp += 5`, `hp = max_hp`, banner `EVENT_BANNER_LIFE_UP`.
    - `MISC_POTION` (10): `hp += 50` acotado a `max_hp`.
  - Si `progress_id != 0`, activa el flag y emite `GAME_EVENT_FACT_ITEM_COLLECTED`.

### Reliquias y efecto (`MANY_RELIQ`)

| Reliquia | Efecto en Many |
|---|---|
| `RELIC_IORI_HIDEOUT_KEY` (1) | Llave (sin habilidad directa en `many`; abre abertura por flag). |
| `RELIC_VAMPIRE_KILLER` (2) | `has_vampire_killer`: +10 daño, látigo más largo y claro. |
| `RELIC_DOBLE_JUMP` (3) | `has_double_jump`: permite un segundo salto en el aire. |
| `RELIC_CROSS` (4) | `has_cross` (flag). |
| `RELIC_TAROT_CARD` (5) | `has_tarot_card` (flag). |
| `RELIC_HIGH_JUMP` (6) | `has_high_jump`: super salto con ABAJO + ARRIBA + CRUZ. |

## 7. Progresión: experiencia y nivel

`many_add_exp(many, enemy_exp)` (llamado al derrotar enemigos):

- Si `level + 1 >= 100`, no hace nada.
- Suma `exp`.
- Si `exp >= get_next_exp(level + 1)`:
  - `level++`, `att++`.
  - Calcula `diff = get_hp_update(next_level) - max_hp`; suma `diff` a `max_hp` y `hp`.
  - Banner `EVENT_BANNER_LEVEL_UP`, SFX `AUDIO_SFX_LIFEUP`.
- Fórmulas:
  - `get_next_exp(n) = 25*n² + 25*n − 50`.
  - `get_hp_update(level)`: comienza en 70 y multiplica iterativamente por
    `1.042159990771856` (constante precalculada) `level−1` veces, redondeando con `+0.5`.
  - Usa `double` solo aquí (fuera del bucle caliente); no hay FPU en PS1, usar con moderación.

## 8. Animaciones y render

- `update_animation(SPRITE_OBJECT*)` (en `graphics/animation.c`) alterna
  `current_frame` en ping-pong (`anim_dir ±1`), devuelve 1 al llegar a un extremo.
- Cada estado usa un TIM:
  - `MANYBAS.TIM` (idle, salto, caída, agachado, daño, backdash, highjump),
  - `MANYACT.TIM` (run), `MANYATK.TIM` (ataques), `MANYDIE.TIM` (muerte).
- `many_render_in_camera(cam_x, cam_y)` dibuja látigo y sprite; el sprite se centra en X
  respecto al ancho de colisión y se alinea abajo; parpadea con `invulnerable_timer & 2`;
  se voltea horizontalmente con `!direction`.
- El parpadeo de i-frames usa el timer, invisible cuando está activo.
- `many_draw_sprite` dibuja con `Z_MANY`; `many_draw_whip` con `Z_WHIP`.
- Cara/retrato: `many_load_face()` carga `many_tim` (incbin `Many-face.tim` del
  `CMakeLists.txt`) en `s_many_face_texture`; `many_render_face(x, y)` lo dibuja 64×64 en UV
  `(0,192)` (usado por pausa y retratos de diálogo).

## 9. Integración con el bucle

- El bucle de gameplay llama a `many_update_in_level(held, pressed, history, level)` tras
  la lógica de NPC/banners.
- Si Many está muerto pero hay un banner activo, el bucle también llama a
  `many_update_in_level(0, 0, ...)` para seguir la secuencia de muerte.
- `many_update_idle_animation()` solo anima el estado IDLE (usado mientras hay
  conversación o muerte de jefe).
- `level_manager_spawn_player()` posiciona a Many con `many_set_position` (resetea
  velocidades, `drop_through_row`, backdash, landing, `grouded = 1`).
- `many_auto_walk_step(dir)` mueve a Many paso a paso en las transiciones de puerta.
