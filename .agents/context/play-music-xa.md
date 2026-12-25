### 5. Reproducir con PSn00bSDK v0.24 (esquema)


```c
#include <psxcd.h>

static CdlFILE xa_file;

void xa_init(void) {
    CdInit();
    CdSearchFile(&xa_file, "\\MUSIC.XA;1");
}

void xa_play(int channel) {
    uint8_t mode = CdlModeSpeed | CdlModeRT | CdlModeSF;  // 2x, XA en tiempo real, filtro activo
    CdControl(CdlSetmode, &mode, 0);

    CdlFILTER filter = { .file = 1, .chan = channel };    // coincide con -F 1 -C n
    CdControl(CdlSetfilter, &filter, 0);

    CdControl(CdlReadS, &xa_file.pos, 0);                 // empieza a reproducir
}
```

**Loop**: el drive no repite XA por sí solo. Lo más sencillo es contar frames desde que inicias la pista. Cuando llegues a la duración de la canción (en segundos × 60 en NTSC o × 50 en PAL), vuelves a llamar a xa_play(channel). Habrá un pequeño hueco por el tiempo de búsqueda del lector. Para cambiar de canción basta con cambiar chan.


Con la duración de cada canción en segundos y multiplicando por la frecuencia de pantalla:

| Canción | Duración | NTSC (60 fps) | PAL (50 fps) |
| :--- | :---: | ---: | ---: |
| castle-intro | 1:44 = 104 s | 6240 frames | 5200 frames |
| dark-palace-of-waterfalls | 2:46 = 166 s | 9960 frames | 8300 frames |
| iori-theme | 2:02 = 122 s | 7320 frames | 6100 frames |


**Dos ajustes que conviene hacer**
1. **El NTSC real no es 60 Hz exactos, sino unos 59,94 Hz**. Con 60 el contador cuenta frames que duran un poco más de lo calculado, así que la canción se reinicia aprox. 0,1 % tarde (unos 0,1 s en la canción más larga). Si quieres afinar, estos son los valores con 59,94 Hz:
    - castle-intro: 6234
    - dark-palace-of-waterfalls: 9950
    - iori-theme: 7313

    En PAL sí se usa 50 sin problema.

2. **Tus duraciones están redondeadas al segundo**, por lo que el error puede ser de ±1 s. Si la canción termina antes de que el contador llegue al límite, oirás un silencio. Si el contador llega antes, se cortará el final.

**Cómo usarlos en código**
```c
#define XA_TRACKS 3

static const int xa_frames[XA_TRACKS] = { 6234, 9950, 7313 };  // NTSC, 59.94 Hz
// static const int xa_frames[XA_TRACKS] = { 5200, 8300, 6100 }; // PAL

static int xa_current = 0;   // canal actual (0, 1 o 2)
static int xa_counter = 0;

void xa_start(int channel) {
    xa_current = channel;
    xa_counter = 0;
    xa_play(channel);        // la función del ejemplo anterior
}

void xa_update(void) {       // llamar una vez por frame, tras VSync()
    if (++xa_counter >= xa_frames[xa_current]) {
        xa_start(xa_current);  // reinicia la misma canción
    }
}
```

Los índices coinciden con los canales que grabaste con -C: 0 = castle-intro, 1 = dark-palace-of-waterfalls y 2 = iori-theme.

### Ir al segundo X

Puedes saltar a un sector concreto del archivo y empezar a leer desde ahí. Solo hay que calcular qué sector corresponde a ese segundo.

**El cálculo**

Una canción estéreo a 37800 Hz ocupa 18,75 sectores por segundo. Es lo mismo que 75/4, por eso el cálculo sale en enteros. En el archivo intercalado, esos sectores de tu canción aparecen uno cada `stride` sectores. Entonces:

```
ciclo  = segundos × 75 / 4          (1 ciclo = 1 sector de tu canción)
sector = LBA_inicio_del_archivo + ciclo × stride
```

El stride es 8 si intercalaste para 2x y 4 si fue para 1x. El canal no cambia el cálculo. Al caer en un inicio de ciclo, el filtro (`CdlSetfilter`) elige tu canal igual que antes.

La resolución es de 1/18,75 s, es decir unos 53 ms, de sobra para un punto de bucle.

**Código**

Es una variante de `xa_play` que acepta un punto de inicio en milisegundos:

```c
#define XA_STRIDE 8     // 8 = 2x (CdlModeSpeed), 4 = 1x

void xa_play_from(int channel, uint32_t start_ms) {
    uint8_t mode = CdlModeSpeed | CdlModeRT | CdlModeSF;
    CdControl(CdlSetmode, &mode, 0);

    CdlFILTER filter = { .file = 1, .chan = channel };
    CdControl(CdlSetfilter, &filter, 0);

    uint32_t cycle = (start_ms * 75) / 4000;
    int lba = CdPosToInt(&xa_file.pos) + cycle * XA_STRIDE;

    CdlLOC loc;
    CdIntToPos(lba, &loc);
    CdControl(CdlReadS, &loc, 0);
}
```

`CdPosToInt` y `CdIntToPos` son las funciones de conversión de `psxcd.h`. No verifiqué los nombres exactos en la v0.24, así que confírmalos en el ejemplo `cdxa` o en el header.

**Ajustar el temporizador del loop**

Como ahora empiezas a mitad de la canción, el contador de vblanks debe medir solo lo que queda hasta el final, no la duración completa. Ejemplo con un punto de loop propio por canción:

```c
// duración y punto de reinicio en milisegundos, por canción
static const uint32_t xa_len_ms[XA_TRACKS]  = { 104000, 166000, 122000 };
static const uint32_t xa_loop_ms[XA_TRACKS] = {  12000,  20000,      0 };  // ejemplo

static int      xa_current;
static uint32_t xa_start_tick, xa_run_frames;

static uint32_t ms_to_frames(uint32_t ms) { return (ms * 5994) / 100000; }  // NTSC

void xa_start(int ch, uint32_t from_ms) {
    xa_current    = ch;
    xa_start_tick = vblank_count;
    xa_run_frames = ms_to_frames(xa_len_ms[ch] - from_ms);
    xa_play_from(ch, from_ms);
}

void xa_update(void) {
    if ((vblank_count - xa_start_tick) >= xa_run_frames) {
        xa_start(xa_current, xa_loop_ms[xa_current]);   // reinicia en el punto de loop
    }
}
```

Para la primera reproducción usas `xa_start(ch, 0)`. En PAL cambia `5994/100000` por `50/1000` (`(ms * 50) / 1000`).

**Limitaciones**

- **El salto no es instantáneo.** El lector tarda en buscar el sector, así que oirás un pequeño hueco o corte en cada reinicio. Con XA no se puede lograr un loop perfecto sin pausa. Si quieres uno limpio, las pistas cortas que repiten mucho suelen ir mejor como VAG en la SPU.
- **Los ciclos de las tres canciones deben estar alineados.** Funciona si en el manifiesto las tres canciones empiezan juntas, en la misma vuelta del stride, como en el ejemplo que te di. Si después de que termine la más corta el programa cambia el patrón, los cálculos de las otras podrían desviarse. Prueba el reinicio en `dark-palace-of-waterfalls`, la más larga, para detectarlo.
- **Elige el punto de loop con cuidado.** Un corte de ADPCM en medio de una nota puede sonar a "clic". Conviene un punto donde haya poco volumen, o al inicio de un compás.

### Pausar / Reanudar reproduccion

Lo más simple es **no pedirle la posición al drive**: ya llevas la cuenta del tiempo con el contador de vblanks, así que basta con tres cosas:

1. Detener la lectura con `CdlPause`.
2. Guardar en qué punto de la canción estabas.
3. Al reanudar, reutilizar `xa_play_from()` desde ese punto.

Se puede preguntar al drive con `CdlGetlocP`, pero con XA en modo tiempo real esa lectura es menos fiable y no hace falta. Tu contador ya da una precisión de ~16 ms y el salto de sector tiene una resolución de ~53 ms.

**Cambios al código**

Se añade `xa_base_ms`, que guarda la posición de la canción en el momento en que se inició o reanudó. La posición actual es esa base más el tiempo transcurrido desde entonces:

```c
static uint32_t xa_base_ms = 0;   // posición de la canción al (re)iniciar
static int      xa_paused  = 0;

void xa_start(int ch, uint32_t from_ms) {
    xa_current    = ch;
    xa_base_ms    = from_ms;
    xa_start_tick = vblank_count;
    xa_run_frames = ms_to_frames(xa_len_ms[ch] - from_ms);
    xa_paused     = 0;
    xa_play_from(ch, from_ms);
}

// posición actual dentro de la canción (NTSC 59.94 Hz)
uint32_t xa_position_ms(void) {
    if (xa_paused) return xa_base_ms;
    return xa_base_ms + ((vblank_count - xa_start_tick) * 100000UL) / 5994;
}

void xa_pause(void) {
    if (xa_paused) return;
    xa_base_ms = xa_position_ms();    // congelar la posición ANTES de marcar pausa
    xa_paused  = 1;
    CdControl(CdlPause, 0, 0);
}

void xa_resume(void) {
    if (!xa_paused) return;
    xa_start(xa_current, xa_base_ms); // reanuda desde donde se quedó
}

void xa_update(void) {
    if (xa_paused) return;            // sin avanzar el reloj mientras está pausada
    if ((vblank_count - xa_start_tick) >= xa_run_frames) {
        xa_start(xa_current, xa_loop_ms[xa_current]);
    }
}
```

El orden en `xa_pause()` importa: primero se calcula la posición con `xa_paused == 0` y después se marca la pausa. Si lo inviertes, `xa_position_ms()` devolverá `xa_base_ms` sin sumar el tiempo transcurrido.

Como `xa_start()` recalcula `xa_run_frames` con `len - from_ms`, el final de la canción y el loop siguen funcionando tras reanudar, sin código extra.

Para NTSC, `100000UL/5994` equivale a los 59.94 Hz que usamos. En PAL sería `* 1000UL / 50`.

**Detalles a tener en cuenta**

- **`CdlPause` frente a `CdlStop`.** `CdlPause` deja el motor girando, así que reanudar es rápido. `CdlStop` detiene el motor y el reinicio tarda bastante más. Para un menú de pausa usa `CdlPause`.
- **Comandos del CD ocupados.** El CD procesa un comando a la vez. Si llamas a `xa_pause()` y enseguida a `xa_resume()` en el mismo frame, el segundo `CdControl` puede ignorarse. Revisa si en la v0.24 `CdControl` devuelve un valor de "ocupado" y reintenta, o usa `CdSync`/`CdControlB` entre los dos comandos.
- **Pequeño desfase al reanudar.** El lector tarda unas décimas de segundo en reposicionarse, así que oirás un corte breve al volver. Tu contador ya no cuenta ese tiempo, porque arranca de nuevo en `xa_start()`, por lo que el fin de la canción queda ligeramente desajustado (como mucho esa fracción de segundo). No hace falta corregirlo.
- **Si solo quieres silenciar y no pausar.** El volumen del CD se controla con la mezcla de audio (`CdMix` en `psxcd.h`), pero la canción seguiría avanzando por debajo. Eso es un mute, no una pausa.

Si quieres, puedo añadir también un `xa_stop()` y un cambio de canción con fundido de volumen, que se apoya en la misma mezcla.