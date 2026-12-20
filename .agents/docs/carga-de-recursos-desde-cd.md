# Carga de recursos desde CD

Documenta cómo el juego lee datos del disco: inicialización del controlador, buffer
compartido, imágenes TIM a VRAM, texto/binario, pantalla de carga y la organización de la
imagen CD.

## 1. `engine/cd_loader.c`

### Buffer compartido

```c
#define CD_SECTOR_SIZE 2048
#define CD_BUFFER_SIZE 163840          // 160 KiB
#define CD_MAX_FILE_SIZE (CD_BUFFER_SIZE - (CD_SECTOR_SIZE - 1))

static uint32_t cd_raw_buffer[CD_BUFFER_SIZE / sizeof(uint32_t)];
static uint8_t cd_initialized;
```

- Un único buffer estático de 160 KiB, alineado a 32 bits, para evitar `malloc` y
  fragmentación.
- `CD_MAX_FILE_SIZE` deja margen para el último sector.

### `cd_ensure_init()`

Llama a `CdInit()` una sola vez (bandera `cd_initialized`) y devuelve 1 si el controlador
está listo. Lo usan `cd_loader`, `audio.c` y, a través de ellos, el resto del juego.

### `cd_read_file_to_buffer(path, &size)` (privada)

1. `cd_ensure_init()`.
2. `CdSearchFile(&file, path)` — busca el archivo por ruta ISO (`\ASSETS\...;1`).
3. Valida `0 < file.size <= CD_MAX_FILE_SIZE`.
4. `sector_count = ceil(file.size / 2048)`.
5. `CdControl(CdlSetloc, &file.pos)`.
6. `CdRead(sector_count, cd_raw_buffer, CdlModeSpeed)` (lectura 2x).
7. `CdReadSync(0, 0)`; error si devuelve < 0.
8. Devuelve el tamaño en `*out_file_size`.

Códigos de error negativos: `-2` init, `-3` no encontrado, `-4` tamaño inválido, `-5`
setloc, `-6` read, `-7` sync.

### `cd_load_image(path, CD_TEXTURE *texture)`

1. Lee el archivo TIM al buffer compartido.
2. `GetTimInfo(cd_raw_buffer, &tim)` (0 = OK; si no, `-8`).
3. `LoadImage(tim.prect, tim.paddr)` + `DrawSync(0)`: sube los píxeles a VRAM.
4. Si `tim.mode & 0x8` (TIM con CLUT), sube también la paleta (`tim.crect`, `tim.caddr`).
5. Rellena `CD_TEXTURE`:
   - `mode = tim.mode` (bits 0-1 = profundidad: 0=4bpp, 1=8bpp, 2=16bpp; bit 3 = CLUT).
   - `image_x/y = tim.prect->x/y` (página/coordenada VRAM de la imagen).
   - `clut_x/y = tim.crect->x/y` si hay CLUT, si no 0.

`CD_TEXTURE` (en `cd_loader.h`):

```c
typedef struct {
    uint32_t mode;
    uint16_t image_x, image_y;
    uint16_t clut_x, clut_y;
} CD_TEXTURE;
```

La textura resultante se pasa a las funciones de render (`render_sprt_z`,
`render_poly_ft4_z`), que derivan `tpage` y CLUT.

### `cd_read_txt(path)`

Lee el archivo al buffer compartido y devuelve un `char*` al buffer (terminado en `\0`).
**No** se usa para binarios (audio): usa el buffer compartido y no permite tamaño explícito.
No tiene llamadores en el código actual (solo se declara y define).

### `cd_read_binary(path, buffer, capacity, &out_size)`

- Lee al buffer compartido y copia `file_size` bytes al buffer del llamador (`memcpy`).
- Valida `buffer != NULL` y `file_size <= capacity`.
- Devuelve 0 en éxito o código negativo.
- Lo usa `audio.c` para cargar los VAG a su buffer estático alineado.

## 2. Pantalla de carga: `engine/loader.c`

`loader_show()` se llama en `gameplay_main` cuando cambia el nivel (`currentLevel !=
previous_level`):

1. Usa el TIM embebido `loader_tim` (incbin `Many-loading.tim` en `CMakeLists.txt`).
2. `GetTimInfo`, `LoadImage` de píxeles y CLUT, `DrawSync`.
3. Construye un `CD_TEXTURE` a partir del TIM.
4. Dibuja el sprite en `(32, 112)` tamaño 128×128 y el texto `"JON LEIDER..."` en
   `(200, 220)`.
5. `graphic_display()`, `DrawSync(0)`, `VSync(0)`.

No lee el CD (el TIM va en el ejecutable).

## 3. Organización de la imagen CD: `iso.xml`

El XML lo procesa `mkpsxiso` vía `psn00bsdk_add_cd_image` en `CMakeLists.txt`. Estructura:

```
\SYSTEM.CNF
\CASTLEMA.EXE            (el ejecutable generado)
\ASSETS\
  IMG\
    LOGO.TIM, GAMEOVER.TIM
    MANY\   MANYBAS.TIM, MANYACT.TIM, MANYATK.TIM, MANYDIE.TIM, MANYMISC.TIM
    OZ\     OZSPRT.TIM, OZFACE.TIM
    ENEMIES\ BAT.TIM, ZOMBIE.TIM, SKELETON.TIM, SKTSLD.TIM, MERMAN.TIM,
             AXELORD.TIM, SLDLANCE.TIM, EARTHDEM.TIM
      IORI\  IORIBASE.TIM, IORIRUN.TIM, IORIATK.TIM, IORIP1.TIM, IORIP2.TIM,
             IORISFX.TIM, IORIDEF.TIM, IORIFACE.TIM
    TEXTURES\ DOOR.TIM
      TILESETS\ TLSTENT.TIM, TLSTEXT.TIM
      BCKG\   BGENT.TIM, BGEXT.TIM
  SOUNDS\
    MUSIC.XA            (type="xa")
    SFX\ LASH.VAG, LAND.VAG, SCREAM.VAG, LVLP.VAG, MNYPK.VAG, BGDRP.VAG, BURN.VAG, STBPSH.VAG
```

- Los nombres de archivo en el disco son 8.3 en mayúsculas; el código usa rutas ISO con
  `;1` al final (p. ej. `"\\ASSETS\\SOUNDS\\MUSIC.XA;1"`).
- Los archivos `.tim` del repositorio tienen nombres distintos en disco (p. ej.
  `Castlemanya-logo.tim`) y se renombran en el XML a los nombres 8.3 que usa el código.
- Hay un `<dummy sectors="1024"/>` al final para rellenar el disco.
- **No hay pista CD-DA** en el XML actual: la música se incluye como archivo `type="xa"`
  (`MUSIC.XA`), coherente con `engine/audio.c`.

## 4. Cachés y recargas

- `level_manager` cachea el tileset por nombre (`s_cached_tilename`) y los fondos del nivel
  (`s_background_tim`, `s_background_count`, `s_cached_level`), y solo lee del CD al cambiar
  de nivel. `level_manager_invalidate_texture_cache()` se llama al inicio de
  `gameplay_main()` para forzar recarga.
- Los tilesets y fondos actuales son TIM de 4bpp. `level_manager` reubica sus
  CLUT en slots exclusivos a partir de `(0, 480)`, porque las coordenadas CLUT
  embebidas en esos archivos coinciden.
- `door_init()` carga `DOOR.TIM` una vez al inicio de `gameplay_main`.
- `misc_init()` carga `MANYMISC.TIM` una vez.
- Cada módulo de enemigo carga su TIM una sola vez con su bandera `*_loaded` (`enemy_system_init`
  llama a los `*_init` de los tipos presentes en la sala).
- `many_load_assets()` carga los 4 TIM de Many una vez al inicio; `many_load_face()` (TIM
  incbin) se llama tras cada carga de sala.

## 5. Interacción con el audio

Las lecturas de CD (que usan el modo `CdlModeSpeed` y mueven la unidad) pueden interrumpir
la reproducción XA. Por eso:

- `gameplay_main` pausa la música antes de cargar recursos y la reanuda después.
- En cada frame, `audio_ensure_music()` comprueba el estado del CD y reanuda la música desde
  la posición estimada si fue interrumpida.

Ver [musica-y-efectos-de-sonido.md](musica-y-efectos-de-sonido.md).
