# Enemigos, IA, combate y animación de muerte

Describe el sistema de enemigos (`gameplay/enemy.c` y módulos por tipo), su ciclo de vida,
el combate contra Many y la animación de muerte por categoría.

## 1. Estructura `Enemy`

Definida en `gameplay/enemy.h`. Campos principales:

- **Identidad**: `id` (ID estable único para eventos), `type` (`EnemyType`), `weaponType`,
  `active`, `state` (estado interno del tipo), `progress_id` (persistencia).
- **Conversación** (para NPCs): `conversation_id`, `conversation_range_x`,
  `conversation_portrait_id`, `conversation_trigger` (`MANUAL`/`AUTO`),
  `conversation_start_state`, `conversation_end_state`, `conversation_repeatable`.
- **Posición/física**: `x`, `y`, `initial_x`, `initial_y`, `target_x`, `target_y`,
  `return_y`, `velocity_x`, `velocity_y`, `direction`.
- **Combate**: `hp`, `max_hp`, `level`, `damage`, `exp`, `invulnerable_timer`,
  `hit_this_attack`, `respawn_timer`, `attack_cooldown_timer`.
- **Hitbox/animación**: `col_w`, `col_h`, `anim` (`SPRITE_OBJECT`), `weapon_offset`.
- **Muerte**: `category` (`NORMAL`, `SUBENEMY`, `BOSS`), `is_dying`, `death_timer`,
  `death_duration`, `death_state`.
- **Proyectil**: `weapon_fired`, `projectile_active`, `projectile_u/v`,
  `projectile_x_fp/y_fp/vx_fp/vy_fp` (punto fijo).

### Tipos (`EnemyType`)

`ENEMY_NONE`, `ENEMY_BAT`, `ENEMY_ZOMBIE`, `ENEMY_SKELETON`, `ENEMY_BLOODY_ZOMBIE`,
`ENEMY_FLYING_DEMON`, `ENEMY_IORI`, `ENEMY_OZIEL`, `ENEMY_MERMAN`,
`ENEMY_AXE_LORD_BLUE`, `ENEMY_SOLDIER_LANCE`.

Categorías y duración de muerte (`enemy.h`):

| Categoría | Duración | Enemigos |
|---|---:|---|
| `ENEMY_CATEGORY_NORMAL` | 30 frames | Bat, Zombie, Skeleton, Bloody Zombie, Oziel, Merman, Axe Lord Blue, Soldier Lance |
| `ENEMY_CATEGORY_SUBENEMY` | 60 frames (constante `ENEMY_DEATH_DURATION_SUBENEMY = 60`) | Flying Demon |
| `ENEMY_CATEGORY_BOSS` | 300 frames (constante `ENEMY_DEATH_DURATION_BOSS = 300`) | Iori |

Los niveles de combate usados para escalar la experiencia son: Bat 1, Zombie 1,
Skeleton 3, Bloody Zombie 4, Merman 1, Axe Lord Blue 4, Soldier Lance 4, Flying Demon 8 e Iori 10. Una configuración de sala
puede fijar `level` explícitamente; si no lo hace, `enemy_reset` usa el nivel base del tipo.

> Nota: el plan de animación de muerte citaba 120/480 frames; en `enemy.h` las constantes
> actuales son 60/300 y las configuraciones de cada tipo fijan la duración.

## 2. Carga de recursos por sala: `enemy_system_init()`

En `enemy.c`:

1. Valida nivel/sala.
2. Recorre los 12 enemigos de la configuración de la sala y marca qué tipos se necesitan;
   un tipo inválido hace fallar la carga.
3. Llama a los `*_init()` de cada tipo necesario (cargan su TIM una sola vez, con cache
   `*_loaded`):
   - `bat_init`, `zombie_init`, `merman_init`, `ground_enemy_init` (solo los tipos
     terrestres que requiere la sala), `flying_demon_init`, `iori_init`, `oziel_init`.
4. Devuelve 0 si todos cargaron.

`gameplay_main` lo llama antes de `level_manager_load_room`.

## 3. Inicialización y reset

- `enemy_init(enemy, type, x, y)`: fija valores comunes (categoría normal, sin muerte) y
  despacha a `ground_enemy_setup` o `bat_setup`, `zombie_setup`, `flying_demon_setup`,
  `iori_setup`, `oziel_setup`, que rellenan stats, hitbox, animación y `active`.
- `enemy_reset(enemy)`: reinicializa con el mismo tipo y `initial_x/initial_y`
  (`enemy_init(enemy, enemy->type, enemy->initial_x, enemy->initial_y)`).
- En `level_manager_load_room`, antes del reset, si el `progress_id` del enemigo está en
  progreso se elimina; si no, se llama a `enemy_reset` y se restaura el `active`
  configurado.

## 4. Actualización: `enemy_update()`

1. **Si `is_dying`**:
   - `death_timer++`.
   - Si el tipo tiene `EnemyDeathOps` con `update` (Bat e Iori), lo llama; si no, genera
     flamas de muerte deterministas (`enemy_update_death_flames`, cada 3 frames, dentro del
     hitbox).
   - Al llegar a `death_duration`: `is_dying = 0`.
     - Zombie → `state = ZOMBIE_STATE_RESPAWN_WAIT`, `respawn_timer = 75` (reaparece).
     - Merman → conserva `active = 1`, entra en `MERMAN_STATE_RESPAWN_WAIT` y
       usa un retraso aleatorio de 120–300 frames (2–5 segundos a 60 FPS).
     - Otros → `active = 0`; con `progress_id != 0` además `type = ENEMY_NONE`
       (eliminado del todo).
   - Retorna (no ataca ni recibe daño).
2. Si `!active` y no es zombie: no hace nada.
3. Decrementa `invulnerable_timer`.
4. Despacha por tipo:
   - `ground_enemy_supports_type` (Skeleton, Bloody Zombie, Axe Lord Blue y Soldier Lance)
     → `ground_enemy_update`.
   - Bat → `bat_update`; Zombie → `zombie_update`; Merman → `merman_update`;
     Flying Demon → `flying_demon_update`;
     Iori → `iori_update`; Oziel → `oziel_update`.

### Tipos de comportamiento (resumen)

- **Bat** (`bat.c`): estados `HANGING` (reposo en techo hasta que Many se acerca:
  `|dx| ≤ 120` y `dy` entre −16 y +140), `WAKING` (animación de despertar), vuelo hacia
  Many a `BAT_SPEED = 2`. HP 1, daño 1, exp 10.
- **Zombie** (`zombie.c`): emerge de la tierra (invulnerable mientras emerge), camina a 1
  px/frame, daño por contacto solo cuando está `WALKING`; si choca contra pared o cae al
  vacío, se destruye y reaparece cerca de Many tras 75 frames.
- **Merman** (`merman.c`): recorre un arco vertical entero de 160 px en 64 frames,
  usando la parábola `4*h*t*(duración-t)/duración²`, y anima de forma continua sus 8
  cuadros de 32×48. Al descender usa la colisión normal del nivel y aterriza sobre el
  primer suelo válido. En reposo desacelera la animación de 6 a 46 frames por cuadro
  hasta detenerse. Inmediatamente después aplica un parpadeo con intensidad decreciente
  durante 2 segundos hasta quedar completamente oculto, sin atravesar el suelo. Después
  espera un tiempo aleatorio de 2–5 segundos, vuelve a su Y inicial y selecciona otra X
  dentro de la cámara visible. Al morir tampoco se desactiva: reproduce la muerte durante
  30 frames y usa el mismo retraso aleatorio, sin registrar progreso permanente.
- **Ground enemies** (`ground_enemy.c`, Skeleton, Bloody Zombie, Axe Lord Blue y
  Soldier Lance): configurados por una
  tabla `GroundEnemyConfig` (TIM, velocidades, rangos de visión/patrulla, HP, daño, exp,
  cuadros de animación, UV/tamaño individual por cuadro y arma). Caminan/patrullan, atacan en rango con arma acoplada
  (`WEAPON_TYPE_ATTACHED`) y el Skeleton además lanza hueso (`WEAPON_TYPE_PROJECTILE`).
  Estados: `WALKING` y `ATTACKING`. Al terminar la animación de ataque permanece en
  `WALKING` con `attack_cooldown_timer = config->attack_cooldown` (45 frames Skeleton,
  36 Bloody Zombie): se detiene, orienta hacia Many si está en rango vertical y espera a
  que el timer llegue a 0 antes de volver a caminar/atacar, aunque Many siga en su área de
  ataque. Axe Lord Blue usa los cuadros 0–3 para caminar y 4–7 para atacar; Soldier
  Lance usa 0–1 para caminar y 2–3 para atacar. Sus armas están integradas en los
  cuadros, por lo que su hitbox cubre únicamente la extensión frontal del sprite.
  Al entrar en combate se usa un subestado configurable de posicionamiento, pausa y
  golpe. Skeleton controla la distancia media para disparar sin exponerse al cuerpo a
  cuerpo; Soldier Lance y Axe Lord Blue controlan una distancia corta y, tras una breve
  pausa, avanzan con una embestida durante el ataque. El control de distancia prueba el
  soporte bajo el siguiente paso para no abandonar voluntariamente la plataforma.
- **Flying Demon** (`flying_demon.c`): subenemigo volador. Su vuelo usa tres cuadros
  de 64×64, 64×64 y 48×64. El ataque a distancia comienza en el sprite 4 (64×64),
  carga en el sprite 5 (48×64) y dispara desde el sprite 6 (80×64); el proyectil ocupa
  su propio sprite 7 de 32×32. Su ataque melee (`ATTACK_RECOVERY`) alterna entre
  proyectil y embestida y descansa 180 frames entre ataques. La trayectoria de
  la embestida (`ATTACK_RECOVERY`) y el retorno (`RETURNING`) usa interpolación Q8 con easing
  y arco vertical (`flying_demon_lerp_q8`, `_ease_out_q8`, `_ease_in_out_q8`, `_arc_q8`):
  `FLYING_DEMON_LUNGE_FRAMES = 36` (ease-out) y `FLYING_DEMON_RETURN_FRAMES = 48`
  (ease-in-out). Tras la embestida elige otra coordenada X dentro de los límites del nivel.
  El hitbox cubre el área efectiva de 64×64 del sprite. Campos auxiliares en `Enemy`:
  `return_x`, `attack_start_x/y`, `attack_timer`, `attack_duration`; `weapon_fired`
  conserva qué ataque corresponde al siguiente ciclo.
- **Iori** (`iori.c`): jefe; estados propios, ataques acoplados y proyectiles, animación de
  muerte propia con 5 cuadros de `IORIDEF.TIM` y cinemática de KO estilo King of Fighters
  en punto fijo Q8 (`IORI_KO_FP_SHIFT = 8`). La muerte la gestiona `iori_update_defeated`
  con fases en `enemy->death_state` (`IoriDeathPhase`): `LAUNCH` (vuelo inicial lanzado
  hacia atrás y arriba con `IORI_DEATH_LAUNCH_VX = 4` y `IORI_DEATH_LAUNCH_VY = -6`,
  cámara lenta actualizando la física 1 de cada `IORI_DEATH_SLOWMO_DIV = 2` frames, sprites
  1 subiendo y 2 cayendo), `BOUNCE_UP` (sprite 4, rebote amortiguado con
  `IORI_DEATH_BOUNCE_DAMPING = 140/256`), `BOUNCE_DOWN` (sprite 5) hasta que el rebote
  quede por debajo de `IORI_DEATH_MIN_BOUNCE_VY = 3 px`, con fricción horizontal
  `IORI_DEATH_FRICTION_DAMP = 170/256` en cada contacto, y `FINAL` (sprite 5 tendido).
  Al entrar en `FINAL`, la secuencia se considera terminada inmediatamente; los
  300 frames configurados para la categoría actúan solo como límite de seguridad.
  Gravedad `IORI_DEATH_GRAVITY_Q8 = 64` (0.25 px/frame²) y caída máxima 8 px/frame.
  Las velocidades Q8 se guardan en `velocity_x`/`velocity_y`, `respawn_timer` indica los
  subpasos de física del frame y `attack_cooldown_timer` cuenta los rebotes. El render usa
  `enemy->anim.current_frame` (0..4).
- **Oziel** (`oziel.c`): NPC no hostil (`ENEMY_OZIEL`); su `oziel_update` solo actualiza su
  estado (IDLE/TALK); no inflige daño por contacto ni puede ser dañado por el látigo.

## 5. Combate contra Many: `level_manager_render_entities()`

La lógica de combate se ejecuta al renderizar las entidades de la sala (cuando no hay banner
activo):

### Golpe del látigo a enemigos

Para cada enemigo:

- Si `!whip_active`, limpia `hit_this_attack` (marca por ataque).
- Si el látigo está activo, el enemigo no está muriendo, `!hit_this_attack`, colisiona con
  su caja (`enemy->x, y, col_w, col_h`) y se permite daño:
  - `invulnerable_timer == 0`
  - no es `ENEMY_OZIEL`
  - no es Zombie salvo en `ZOMBIE_STATE_WALKING`
  entonces:
  - `hit_this_attack = 1`
  - `enemy_take_damage(enemy, many.att + (has_vampire_killer ? 10 : 0))`
  - efecto visual de impacto en el centro de la intersección
  - si devuelve `killed`:
    - SFX `AUDIO_SFX_BURN`
    - `many_add_exp(enemy->exp, enemy->level)`
    - emite `GAME_EVENT_FACT_ENEMY_DEFEATED(level, room, enemy->id, enemy->type)`
    - si `progress_id != 0`, activa el flag de progreso

### Daño de enemigos a Many

Tres fuentes, todas comprobadas contra el hurtbox de Many
(`many_get_hurtbox`) y desactivadas si `enemy->is_dying`:

1. **Arma acoplada** (`ground_enemy_get_attached_weapon_hitbox` o
   `iori_get_attack_hitbox`): si colisiona, `many_take_damage(many, enemy->damage, weapon_x)`.
2. **Proyectil** (`WEAPON_TYPE_PROJECTILE` o Iori con `projectile_active`): calcula la caja
   del proyectil (16×16 o según tipo: `GROUND_ENEMY_WEAPON_W/H`, Iori 24×16); si toca el
   hurtbox, daña y reinicia el proyectil; si Many está en i-frames pero el proyectil lo
   toca, también se reinicia (no lo atraviesa); si sale de pantalla, se reinicia.
3. **Contacto**:
   - Oziel: no inflige daño.
   - Ground enemies: sí (siempre que esté activo).
   - Otros: Zombie solo en `WALKING`; resto sí.

Tras el primer daño válido en el frame se pone `many_can_take_damage = 0` para evitar
multi-golpes en el mismo frame.

### `enemy_take_damage(enemy, damage)`

En `enemy.c`:

- Rechaza si `!active || is_dying`.
- Despacha a `zombie_take_damage`, `iori_take_damage`, `oziel_take_damage` (que tienen
  reglas propias, p. ej. Zombie invulnerable al emerger, Oziel nunca recibe daño).
- Para el resto: si `invulnerable_timer > 0` → 0; resta `hp`, pone
  `invulnerable_timer = 10`; si `hp <= 0`, `hp = 0`, `enemy_begin_death(enemy)` y devuelve 1
  (derrotado).

## 6. Muerte animada

### `enemy_begin_death(enemy)`

- Ignora si ya está muriendo.
- `is_dying = 1`, `death_timer = 0`, `death_state = 0`, `invulnerable_timer = 0`,
  `projectile_active = 0`.
- Si el tipo tiene `EnemyDeathOps.start` (Bat: `bat_start_death`, Iori: `iori_start_death`),
  lo llama.

### Render durante la muerte: `enemy_render()`

- Si `is_dying`:
  - Si hay `EnemyDeathOps.render` (Bat/Iori), dibuja con ese render y retorna.
  - Si no, para `SUBENEMY` dibuja el cuerpo solo mientras `death_timer < 60`
    (`ENEMY_SUBENEMY_BODY_VISIBLE_FRAMES`); para el resto no dibuja cuerpo (solo flamas).

### Separación combate / visual

- Mientras `is_dying`, `enemy_update` solo avanza la muerte; `level_manager_render_entities`
  no permite golpearlo (`!enemy->is_dying`), no inflige daño (todas las fuentes lo
  comprueban) y no recibe más golpes.
- La recompensa (exp, evento de derrota, flag de progreso) se registra en el momento del
  golpe mortal (`killed`), no al final de la animación. La eliminación visual
  (`type = ENEMY_NONE`) ocurre al terminar `death_duration`.

### Flamas de muerte

`enemy_update_death_flames` (en `enemy.c`) usa un generador congruencial determinista
(`s_death_flame_seed`) y llama a `misc_death_flame_spawn` cada 3 frames con posiciones
dentro del hitbox (`col_w`, `col_h`). Los sprites/animación viven en `gameplay/misc.c`
(`DEATH_FLAME_MAX = 24`).

### Bloqueo de Many en muerte de jefe

`level_manager_is_boss_death_active()` devuelve 1 si algún enemigo activo, `is_dying` y de
categoría `BOSS` (Iori). En `ui/gameplay.c`:

- Mientras está activo, Many se cambia a `IDLE` una sola vez y se actualiza con entradas
  neutras, conservando la gravedad y las colisiones para que termine cualquier caída o
  aterrizaje. Se renderiza la sala y se continúa el bucle.
- Al terminar, se libera el bloqueo y el juego sigue.
- Muertes normales y de subenemigo no bloquean a Many.

## 7. Resumen del flujo de derrota de un enemigo con `progress_id`

```
Látigo golpea → enemy_take_damage → hp<=0 → enemy_begin_death (is_dying=1)
   → se registra: exp, GAME_EVENT_FACT_ENEMY_DEFEATED, progress_set(progress_id)
   → durante death_duration: animación de muerte (sin combate)
   → al terminar: active=0; si progress_id != 0 → type=ENEMY_NONE
Al recargar la sala: progress_has(progress_id) → type=ENEMY_NONE (no reaparece)
```
