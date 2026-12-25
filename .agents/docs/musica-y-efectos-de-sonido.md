# Música de fondo y efectos de sonido

Documenta el subsistema de audio (`engine/audio.c` / `audio.h`): efectos VAG cargados una
vez en la SPU y música XA desde el CD, su política de canales/memoria, la pausa/reanudación,
el loop y la convivencia con las lecturas del CD.

## 1. Política de recursos

Cabecera de `audio.c`:

- **SPU RAM (512 KiB)**: los primeros 4 KiB (`0x0000..0x0FFF`) son reservados por la consola
  y el SDK (buffer dummy en `0x1000`).
- **Voces SPU 0..12 reservadas para SFX**, una por efecto, para que dos efectos distintos
  nunca se corten entre sí. Ningún otro sistema debe usar estas voces. Si un mismo efecto se
  vuelve a disparar mientras suena, se reinicia en su propia voz.
- **Muestras cargadas una sola vez**, asignadas secuencialmente desde `0x1010`
  (`AUDIO_SPU_START_ADDR`), con cada inicio y cada transferencia DMA (bloques de 64 bytes)
  alineados a 64 bytes.
- **Música**: XA-ADPCM desde el disco; no consume SPU RAM.

## 2. Efectos de sonido (SFX)

### Tabla de slots (`audio_sfx[]`)

| ID (`AudioSfxId`) | Archivo en CD | Voz SPU | `gain_steps` |
|---|---|---:|---:|
| `AUDIO_SFX_LASH` | `\ASSETS\SOUNDS\SFX\LASH.VAG` | 0 | 0 |
| `AUDIO_SFX_LAND` | `\ASSETS\SOUNDS\SFX\LAND.VAG` | 1 | 0 |
| `AUDIO_SFX_SCREAM` | `\ASSETS\SOUNDS\SFX\SCREAM.VAG` | 2 | 0 |
| `AUDIO_SFX_BACKSLASH` | `\ASSETS\SOUNDS\SFX\BCKSLH.VAG` | 3 | 0 |
| `AUDIO_SFX_LIFEUP` | `\ASSETS\SOUNDS\SFX\LVLP.VAG` | 4 | 3 |
| `AUDIO_SFX_MONEY_PICKUP` | `\ASSETS\SOUNDS\SFX\MNYPK.VAG` | 5 | 4 |
| `AUDIO_SFX_BAG_DROP` | `\ASSETS\SOUNDS\SFX\BGDRP.VAG` | 6 | 4 |
| `AUDIO_SFX_BURN` | `\ASSETS\SOUNDS\SFX\BURN.VAG` | 7 | 1 |
| `AUDIO_SFX_PUNCH` | `\ASSETS\SOUNDS\SFX\PUNCH.VAG` | 8 | 1 |
| `AUDIO_SFX_STONE_PUSH` | `\ASSETS\SOUNDS\SFX\STBPSH.VAG` | 9 | 0 |
| `AUIDO_SFX_IORI_INTRO` | `\ASSETS\SOUNDS\SFX\IORI01.VAG` | 10 | 0 |
| `AUIDO_SFX_IORI_H1` | `\ASSETS\SOUNDS\SFX\IORIH1.VAG` | 11 | 4 |
| `AUIDO_SFX_IORI_H2` | `\ASSETS\SOUNDS\SFX\IORIH2.VAG` | 12 | 4 |
| `AUIDO_SFX_IORI_S1` | `\ASSETS\SOUNDS\SFX\IORIS1.VAG` | 13 | 4 |
| `AUIDO_SFX_IORI_S2` | `\ASSETS\SOUNDS\SFX\IORIS2.VAG` | 14 | 4 |
| `AUIDO_SFX_IORI_HURT` | `\ASSETS\SOUNDS\SFX\IORIHRT.VAG` | 15 | 0 |
| `AUIDO_SFX_IORI_WIN` | `\ASSETS\SOUNDS\SFX\IORIWN.VAG` | 16 | 0 |
| `AUIDO_SFX_IORI_DIE` | `\ASSETS\SOUNDS\SFX\IORID.VAG` | 17 | 0 |

`AUDIO_SFX_COUNT` = 18.

### `audio_init()`

Es idempotente (`audio_spu_initialized`):

1. `SpuInit()` una sola vez.
2. Registra `audio_xa_vblank` con `VSyncCallback` una sola vez.
3. Volúmenes: `SpuSetCommonMasterVolume(0x3fff, 0x3fff)` y
   `SpuSetCommonCDVolume(0x7fff, 0x7fff)`.
4. Silencia las voces SFX (`SpuSetKey(0, AUDIO_SFX_CHANNEL_MASK)`).
5. `cd_ensure_init()` (comparte la inicialización del CD con `cd_loader`).
6. Busca `\ASSETS\SOUNDS\MUSIC.XA;1` (`CdSearchFile`); si no existe → `AUDIO_ERROR_READ`.
7. Carga cada SFX con `audio_load_sfx()`; si alguno falla devuelve su código de error.

`audio_init()` se llama en `gameplay_main()` (en `main()` está comentado).

### Carga de un VAG: `audio_load_sfx(slot)`

- Si ya `loaded`, no hace nada.
- Lee el archivo con `cd_read_binary(path, audio_vag_buffer, AUDIO_VAG_MAX_FILE_SIZE=32768,
  &size)` a un buffer estático alineado a 64 bytes.
- `audio_parse_vag()` valida:
  - tamaño mínimo 48 bytes (`VAG_HEADER_SIZE`), magic `"VAGp"` little-endian (`0x70474156`).
  - `sample_rate` big-endian en offset 16, entre 4000 y 44100 Hz.
  - tamaño de payload (big-endian en offset 12): el archivo debe medir
    `48 + payload` (encabezado estándar) **o** `64 + payload` (variante de `wav2vag` con 16
    bytes de silencio en `0x30..0x3f`).
  - payload no nulo, múltiplo de 16 y dentro del archivo.
- `transfer_size` = payload redondeado hacia arriba a 64 bytes (máx. 32768).
- Dirección SPU = siguiente dirección alineada a 64; falla si excede `0x80000`.
- Si el payload no empieza en 0, mueve los datos (`memmove`).
- **Ganancia** (`gain_steps`): recorre cada bloque ADPCM (16 bytes) y reduce el nibble
  `shift` del encabezado (byte 0) en `gain_steps` (sin pasar de 0): como el shift ADPCM es
  un desplazamiento de amplitud, reducirlo aumenta el nivel.
- Rellena con ceros hasta `transfer_size` y transfiere por DMA:

```c
SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
SpuSetTransferStartAddr(spu_addr);
SpuWrite((const uint32_t *)audio_vag_buffer, transfer_size);
SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
```

- Guarda `spu_addr`, `sample_rate`, `loaded = 1` y avanza `audio_spu_next_addr`.

Direcciones ocupadas (comentadas en el código, con los tamaños actuales):

| Sample | Bytes | Rango SPU |
|---|---:|---|
| dummy SDK | — | `0x1000` |
| `LASH.VAG` | 3008 | `0x1040..0x1C00` |
| `LAND.VAG` | 3840 | `0x1C00..0x2B00` |
| `SCREAM.VAG` | 3968 | `0x2B00..0x3A80` |
| `LVLP.VAG` | 7872 | `0x3A80..0x5940` |
| `MNYPK.VAG` | 3136 | `0x5940..0x6580` |
| `BGDRP.VAG` | 3072 | `0x6580..0x7180` |
| `BURN.VAG` | 5184 | `0x7180..0x85C0` |
| `STBPSH.VAG` | 10368 | `0x85C0..0xAE40` |
| `IORI01.VAG` | 12096 | `0xAE40..0xDD80` |
| `IORI02.VAG` | 3904 | `0xDD80..0xECC0` |
| `IORI03.VAG` | 3328 | `0xECC0..0xF9C0` |
| `IORI04.VAG` | 1408 | `0xF9C0..0xFF40` |
| `IORI05.VAG` | 14400 | `0xFF40..0x13780` |

El resto de SPU RAM queda libre (hasta `0x80000`).

### Reproducción: `audio_play_sfx(sfx_id)`

`audio_play_sfx_slot(slot)`:

1. Si el slot no está cargado, no hace nada.
2. Silencia la voz (`SpuSetKey(0, 1<<ch)`).
3. `SPU_CH_FREQ(ch) = getSPUSampleRate(sample_rate)`.
4. `SPU_CH_ADDR(ch) = getSPUAddr(spu_addr)`.
5. Volumen `0x3000` (≈75 %) en ambos lados.
6. ADSR sin envolvente (`ADSR1 = 0x00ff`, `ADSR2 = 0`): suena una vez hasta el final.
7. `SpuSetKey(1, 1<<ch)`.

### Dónde se disparan los SFX

| SFX | Punto de emisión |
|---|---|
| `LASH` | `many_update_in_level` (una vez por ataque, `lash_sfx_played`). |
| `LAND` | `many_update_in_level` al aterrizaje real (`landed_this_frame`). |
| `SCREAM` | `many_take_damage` solo tras validar el daño (no en i-frames/HURT/muerto). |
| `BACKSLASH` | Entrada al estado de backdash; una sola vez por pulsación. |
| `LIFEUP` | `many_collect_relic` y subida de nivel (`many_add_exp`). |
| `MONEY_PICKUP` | `many_collect_misc` (dinero). |
| `BAG_DROP` | Vela golpeada por el látigo cuando suelta dinero. |
| `BURN` | Muerte de enemigo por látigo. |
| `STONE_PUSH` | Definido y cargado; sin uso en el código actual. |
| `IORI_02` | Entrada al estado especial Tonyshak de Iori. |
| `IORI_03` | Entrada al estado especial Guof de Iori. |
| `IORI_04` | Entrada al estado de daño de Iori. |
| `IORI_05` | Cuando Many llega a 0 HP; una vez hasta que recupere HP. |

Los efectos asociados a estados deben dispararse al entrar al estado, no en la actualización
de cada frame: reproducir el mismo ID reinicia su voz SPU y evita que la muestra avance.

## 3. Música de fondo XA

### Archivo y canales

`\ASSETS\SOUNDS\MUSIC.XA;1` contiene pistas XA intercaladas. Canales (`audio.h`):

| Constante | Canal | Pista XA | Uso | Duración | Loop |
|---|---:|---:|---|---:|---:|
| `AUDIO_XA_MENU_CHANNEL` | 0 | 1 | Menú principal (`ui/menu.c`) | 46 s | desde segundo 0 |
| `AUDIO_XA_GAME_OVER_CHANNEL` | 1 | 2 | Game over (`ui/game_over.c`) | 9 s | **sin loop** (se detiene al terminar) |
| `AUDIO_XA_LEVEL1_CHANNEL` | 2 | 3 | Nivel 1 | 104 s | desde segundo 43 |
| `AUDIO_XA_LEVEL2_CHANNEL` | 3 | 4 | Nivel 2 (salas ≠ 6) | 166 s | desde 0 |
| `AUDIO_XA_LEVEL2_ROOM7_CHANNEL` | 4 | 5 | Nivel 2, sala 7 (Iori) | 122 s | desde segundo 26 |
| `AUDIO_XA_LEVEL3_CHANNEL` | 5 | 6 | Nivel 3 | 105 s | desde segundo 22 |
| `AUDIO_XA_LEVEL4_CHANNEL` | 6 | 7 | Nivel 4 | 114 s | desde segundo 12 |

`audio_channel_for_room(level, room)` traduce: nivel 1 → canal 2; nivel 2 → canal 4 si
`room == 7` y Iori no ha sido derrotado, si no canal 3; nivel 3 → canal 5; nivel 4 →
canal 6; otros niveles → `0xff` (sin música).

Duración y loop (ms):

```c
#define AUDIO_XA_DURATION_COUNT 7
#define AUDIO_XA_NO_LOOP 0xffffffffu
static const uint32_t audio_xa_duration_ms[7] =
    { 46000, 9000, 104000, 166000, 122000, 105000, 114000 };
static const uint32_t audio_xa_loop_ms[7] =
    { MENU_LOOP_SECOND*1000, AUDIO_XA_NO_LOOP, LEVEL1_LOOP_SECOND*1000,
      LEVEL2_LOOP_SECOND*1000, ROOM7_LOOP_SECOND*1000,
      LEVEL3_LOOP_SECOND*1000, LEVEL4_LOOP_SECOND*1000 };
```

`AUDIO_XA_NO_LOOP` marca una pista que no se repite: al alcanzar su duración se llama a
`audio_stop_music()` en vez de reiniciarla.

`AUDIO_XA_STRIDE = 8` (interleaving 2x).

### Estado del reproductor XA

- `audio_desired_channel` (0..2 o `0xff` = sin música).
- `audio_playing_channel`, `audio_playing`, `audio_paused`.
- `audio_xa_frame_counter` (contador de VBlanks, se actualiza en `audio_xa_vblank` si
  `playing && !paused`) y `audio_xa_start_ms` (posición al iniciar).
- `audio_xa_file` (`CdlFILE`), `audio_xa_file_found`.
- Posición actual: `audio_xa_position_ms() = start_ms + frames_to_ms(frame_counter)`, acotada
  a la duración. Conversión de tiempo según modo de vídeo:
  - NTSC 59.94 Hz: `frames = ms * 5994 / 100000`, `ms = frames * 100000 / 5994`.
  - PAL 50 Hz: `frames = ms * 50 / 1000`, `ms = frames * 1000 / 50`.

### Arrancar un canal: `audio_start_xa_channel(channel, start_ms, reset_counter)`

1. Comprueba archivo e `cd_ensure_init()`.
2. `CdlSetmode` con `CdlModeSpeed | CdlModeRT | CdlModeSF` (2x, XA en tiempo real, filtro
   activo).
3. `CdlSetfilter`: `file = 1`, `chan = channel`.
4. Si `start_ms == 0`: `CdlReadS` desde el inicio del archivo.
   Si no: calcula el sector:

```
cycle  = start_ms * 75 / 4000          // 1 ciclo = 1 sector de la canción
lba    = CdPosToInt(&file.pos) + cycle * AUDIO_XA_STRIDE
CdIntToPos(lba, &loc) → CdlReadS(loc)
```

   (Resolución ≈ 1/18,75 s ≈ 53 ms.)
5. Marca `playing_channel`, `playing = 1`, `start_ms`, y resetea el contador si se pide.

### API de control

| Función | Comportamiento |
|---|---|
| `audio_set_level_music(level, room)` | Calcula canal y lo guarda como deseado. Sin canal → `audio_stop_music()`. Si está pausada, solo actualiza el canal deseado (reinicia posición si cambia). Si ya suena el mismo canal, no hacer nada. Si no: `audio_xa_start_ms = 0`, pausa el CD si estaba reproduciendo, arranca canal desde 0. |
| `audio_pause_music()` | Si hay música sonando y no está pausada: guarda `position_ms = audio_xa_position_ms()`, `CdPause`, fija `start_ms`, resetea contador, `playing = 0`, `paused = 1`. |
| `audio_resume_music()` | Si estaba pausada: si el canal deseado es `0xff` solo limpia pausa; si la posición ≥ duración salta al `loop_ms`; arranca el canal deseado desde `start_ms` con contador a 0; limpia pausa. |
| `audio_stop_music()` | Si suena, `CdPause`; deseado = `0xff`, todo a cero. |
| `audio_play_menu_music()` | Reproduce la pista 1 (menú, canal 0) desde 0 en loop. Si ya suena ese canal no hace nada. La llama `menu_display()` al entrar. |
| `audio_play_game_over_music()` | Reproduce la pista 2 (game over, canal 1) desde 0 sin loop. La llama `game_over_display()` al iniciar la pantalla. |
| `audio_ensure_music()` | Se llama cada frame desde `gameplay_main`, `menu_display` y `game_over_display`. Si hay canal deseado, no pausado: si no está sonando, arranca desde `start_ms`; si el contador de VBlanks supera los frames restantes hasta la duración, **loop** (arranca desde `loop_ms`) o **stop** si `loop_ms == AUDIO_XA_NO_LOOP`; si el CD ya no está leyendo (`CdStatus()` sin `Read/Seek/Play`), reanuda desde la **posición estimada** (no desde el inicio). |

### Loop

El drive no repite XA por sí solo. El loop se hace por tiempo:

- Frames restantes: `audio_xa_remaining_frames(ch)` = frames(duración − `start_ms`).
- En `audio_ensure_music`, cuando `frame_counter >= restantes`, `audio_xa_restart_or_stop` arranca
de nuevo desde `loop_ms` del canal, o detiene la música si la pista es `AUDIO_XA_NO_LOOP`
(game over). Tras detenerse, `audio_desired_channel` vuelve a `0xff`, por lo que sigue en silencio.

### Ciclo de vida en el bucle de juego

En `ui/gameplay.c`:

1. Antes de cargar recursos de una sala/nivel: `audio_pause_music()`.
2. Tras cargar: `audio_set_level_music(currentLevel, currentRoom)` y `audio_resume_music()`.
3. En cada frame, al inicio: `audio_ensure_music()` — las lecturas del CD (texturas, fondos,
   TIM de enemigos) pueden interrumpir el XA; esta llamada lo reanuda desde la posición
   estimada por el contador de VBlanks.
4. Al abrir la pausa: `audio_pause_music()` → `pause_menu_display` →
   `audio_resume_music()`.
5. Al abandonar el nivel (muerte, salida o error): `audio_stop_music()`.
6. `main.c` también llama `audio_stop_music()` tras volver al menú; al entrar de nuevo,
   `menu_display()` llama `audio_init()` y `audio_play_menu_music()`.
7. Game over (`ui/game_over.c`): `game_over_display()` llama `audio_stop_music()`,
   `audio_play_game_over_music()` y `audio_ensure_music()` por frame; la pista 2 (9 s) se
   detiene sola al terminar. Al salir llama `audio_stop_music()`.
8. Menú (`ui/menu.c`): `menu_display()` llama `audio_init()` y `audio_play_menu_music()`, y
   `audio_ensure_music()` en cada frame para reanudar tras la carga del logo y aplicar el loop.

### Notas y limitaciones

- El salto al loop o la reanudación tras una interrupción sufren un pequeño hueco por la
  búsqueda de sector del lector.
- `audio.h` documenta las constantes de canal y de segundo de loop; los valores de duración
  deben mantenerse sincronizados con las canciones reales de `music.xa`.
- La música se incluye en la imagen CD como archivo `type="xa"` en `iso.xml`
  (`MUSIC.XA`), distinta de la propuesta original de pista CD-DA. Ver
  [carga-de-recursos-desde-cd.md](carga-de-recursos-desde-cd.md).
