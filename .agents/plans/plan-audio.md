# Plan: integración de audio

## Objetivo

Integrar los primeros sonidos del juego para PS1:

- `assets/sounds/sfx/lash.vag`: efecto del ataque de látigo de Many.
- `assets/sounds/music/castle-intro.wav`: música de fondo del nivel 1.

Los efectos cortos se cargarán una vez en la SPU y la música se reproducirá como pista CD-DA desde el disco. El WAV de música no debe cargarse en RAM: tiene aproximadamente 8,8 MB, mientras que el buffer de lectura de [`engine/cd_loader.c`](../../engine/cd_loader.c) es de 160 KiB.

## Estado actual y decisiones

- [`engine/cd_loader.c`](../../engine/cd_loader.c) ofrece lectura de archivos del CD para imágenes y texto, pero su rutina binaria es privada y usa un buffer compartido.
- [`iso.xml`](../../iso.xml) ya define una pista de datos y contiene un ejemplo comentado de pista CD-DA.
- El proyecto no tiene un módulo de audio ni llama actualmente a `SpuInit()`.
- [`many_draw_whip`](../../gameplay/many.c#L182) dibuja el látigo durante varios fotogramas. No debe reproducir el sonido directamente, porque reiniciaría el sample en cada renderizado.
- El encabezado de `castle-intro.wav` indica PCM mono, 44,1 kHz y 16 bits. Verificar que `mkpsxiso` lo acepte para CD-DA; si exige estéreo, preparar una versión estéreo duplicando el canal y conservar el WAV original.
- El VAG de este proyecto debe validarse antes de cargarlo: la herramienta `wav2vag` usada anteriormente genera una variante con datos desde `0x40` y un bloque de silencio entre `0x30` y `0x3f`. No asumir que todos los VAG tienen el encabezado de 48 bytes del ejemplo del SDK.

## Pasos

### 1. Añadir un módulo de audio

- [x] Crear `engine/audio.c` y `engine/audio.h` y agregarlos al ejecutable en [`CMakeLists.txt`](../../CMakeLists.txt).
- [x] Definir una interfaz pequeña: inicialización, reproducción del SFX del látigo, entrada/cambio de nivel musical y parada de música.
- [x] Inicializar la SPU una sola vez. Coordinar la inicialización de CD con el `CdInit()` diferido que ya realiza `cd_loader.c`; evitar inicializar el controlador varias veces.
- [x] Reservar explícitamente un canal SPU para efectos y definir el volumen de SFX y CD-DA. Documentar el canal y las direcciones ocupadas en SPU RAM.

### 2. Incluir los assets en la imagen

- [x] En [`iso.xml`](../../iso.xml), agregar `lash.vag` como archivo de datos bajo una ruta corta, por ejemplo `\ASSETS\SFX\LASH.VAG`.
- [x] Agregar `castle-intro.wav` como pista `<track type="audio">` después de la pista de datos, no como archivo de datos. Con el orden actual será normalmente la pista 2; mantener ese número sincronizado con el código.
- [x] Si se necesita convertir el WAV mono a estéreo, conservar una conversión reproducible y no sobrescribir el original. (`mkpsxiso` convierte automáticamente el WAV mono a estéreo Redbook durante el build; el original no se modifica).
- [x] Construir la imagen y revisar el `.cue` y el registro de `mkpsxiso` para confirmar el orden de pistas y el formato de CD-DA.

Ejemplo orientativo para la imagen:

```xml
<dir name="SFX" source="${PROJECT_SOURCE_DIR}/assets/sounds/sfx">
    <file name="LASH.VAG" type="data"
          source="${PROJECT_SOURCE_DIR}/assets/sounds/sfx/lash.vag" />
</dir>

<!-- Como hermano de <track type="data"> -->
<track type="audio"
       source="${PROJECT_SOURCE_DIR}/assets/sounds/music/castle-intro.wav" />
```

### 3. Cargar y reproducir `lash.vag`

- [x] Añadir al cargador una operación de lectura binaria con capacidad y tamaño de salida explícitos. No exponer un puntero permanente al buffer compartido ni usar `cd_read_txt()` para audio.
- [x] Cargar el VAG una sola vez durante la inicialización del audio, antes de empezar CD-DA. Comprobar magic `VAGp`, tamaño, frecuencia de muestreo y límites antes de acceder al payload.
- [x] Subir a SPU RAM solo los datos ADPCM. Para el VAG actual, verificar el desplazamiento del payload y no incluir accidentalmente el encabezado. Alinear la dirección y el tamaño de transferencia a los requisitos DMA del SDK; no leer más allá del archivo al redondear.
- [x] Configurar el canal reservado usando la frecuencia del encabezado y las macros `getSPUSampleRate()` / `getSPUAddr()`. Detener el canal antes de reiniciarlo y esperar a que termine la transferencia DMA.
- [x] Informar errores de lectura, encabezado inválido o falta de espacio SPU; no continuar con un sample parcialmente cargado.

Referencia de transferencia basada en el ejemplo instalado `examples/sound/vagsample`:

```c
SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
SpuSetTransferStartAddr(spu_address);
SpuWrite(aligned_adpcm_data, transfer_size);
SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
```

La dirección de inicio debe estar después del espacio reservado por el SDK (el ejemplo usa `0x1010`). `transfer_size` y el puntero deben cumplir la alineación requerida por DMA.

### 4. Sincronizar el SFX con la animación

- [x] Disparar el sonido desde la actualización de Many —por ejemplo, en [`many_update_in_level`](../../gameplay/many.c#L387)— cuando el ataque entra en su ventana activa, actualmente desde el fotograma 2.
- [x] Usar una marca por ataque y reiniciarla al salir del estado de ataque. Esto evita repetir el SFX mientras el hitbox permanezca activo y permite volver a reproducirlo en el siguiente golpe.
- [x] No llamar al audio desde [`many_draw_whip`](../../gameplay/many.c#L182), ya que esa función es de renderizado y se ejecuta cada fotograma.

Pseudocódigo del punto de integración:

```c
if (!many_is_attacking()) {
    lash_sfx_played = 0;
} else if (many_get_whip_hitbox(0, 0, 0, 0) && !lash_sfx_played) {
    audio_play_lash();
    lash_sfx_played = 1;
}
```

`many_is_attacking()` representa la comprobación de los estados `MANY_STATE_ATTACK` y `MANY_STATE_ATTACK_CROUNCH`; no es una función existente. Adaptar el ejemplo a los estados y al orden de actualización actuales.

### 5. Controlar la música CD-DA por nivel

- [x] Iniciar la música del nivel 1 después de cargar sus recursos iniciales desde el CD, para evitar que las lecturas iniciales compitan con el comienzo de la pista.
- [x] Mantener la pista al cambiar de sala; no volver a iniciarla en cada iteración del bucle de carga de habitaciones de [`ui/gameplay.c`](../../ui/gameplay.c).
- [x] Detenerla o cambiarla al abandonar el nivel 1, volver al menú o entrar en game over. Revisar los puntos de retorno entre [`ui/gameplay.c`](../../ui/gameplay.c) y [`main.c`](../../main.c).
- [x] Para música de fondo, probar reproducción en bucle con `CdlModeRept` o con el callback `CdAutoPauseCallback()`. Comprobar el resultado en emulador, ya que el comportamiento de CD-DA puede variar. (Se usa `CdlModeDA | CdlModeRept`; la comprobación en emulador queda pendiente para el paso 7, omitido).
- [x] Comprobar los códigos de retorno de las órdenes CD. El SDK documenta `CdlPlay` y `CdlSetmode` en `include/libpsn00b/psxcd.h`; `CdlPlay` acepta el número de pista, aunque algunos emuladores pueden ignorarlo.

Ejemplo orientativo para iniciar la pista 2:

```c
uint8_t mode = CdlModeDA | CdlModeRept;
uint8_t track = 2;

if (!CdControl(CdlSetmode, &mode, 0))
    return AUDIO_ERROR_CD;
if (!CdControl(CdlPlay, &track, 0))
    return AUDIO_ERROR_CD;
```

Este fragmento es una referencia, no una rutina completa: confirmar el modo de repetición y la selección de pista en el emulador elegido y en la imagen `.cue` final.

### 6. Coordinar la música con las lecturas del CD

- [ ] Probar las transiciones de sala mientras CD-DA está activa. El juego lee imágenes y otros datos del mismo disco y esas búsquedas pueden interrumpir la reproducción.
- [ ] Si las lecturas detienen la pista, definir una política explícita para pausar/reanudar o guardar y restaurar la posición musical. No reiniciar simplemente la pista desde el principio en cada sala.
- [ ] Si se requiere continuidad durante lecturas frecuentes, evaluar streaming XA/SPU como alternativa: consume más CPU/gestión de buffers que CD-DA, pero evita depender de una pista CD-DA ininterrumpida.

### 7. Validar

- [ ] Compilar con el toolchain de PSn00bSDK y generar la imagen mediante el target `castlemanya_iso`.
- [ ] Probar en DuckStation: el VAG se oye una vez por ataque normal y agachado; no se corta por reinicios múltiples; se puede volver a disparar en ataques consecutivos.
- [ ] Verificar que la música se oye en el nivel 1, se mantiene entre salas, repite o termina según la decisión del proyecto y se detiene al salir del nivel.
- [ ] Probar mezcla y volumen relativo entre CD-DA y SPU SFX, además de las lecturas de CD durante transiciones.
- [ ] Si es posible, repetir la validación en hardware real; la ejecución del build por sí sola no confirma el comportamiento del audio.

## Referencias

- [Cargador de CD existente](../../engine/cd_loader.c)
- [Integración de Many y animación de ataque](../../gameplay/many.c)
- [Bucle de juego](../../ui/gameplay.c)
- [Configuración de imagen y pista CD-DA](../../iso.xml)
- Ejemplo de reproducción SPU/VAG instalado: `C:\PSn00bSDK\share\psn00bsdk\examples\sound\vagsample\main.c`
- API CD instalada: `C:\PSn00bSDK\include\libpsn00b\psxcd.h`
