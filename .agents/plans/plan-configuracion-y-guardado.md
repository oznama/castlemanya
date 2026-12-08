# Plan: configuracion de niveles y guardado de partida

## Objetivo

Separar la configuracion inicial de cada nivel y room del estado mutable de la partida. Permitir cambios en tiempo real (por ejemplo, abrir una abertura o recoger permanentemente una reliquia) y conservar los cambios persistentes al guardar y cargar.

## Principios de diseño

- La configuracion del mundo define el estado inicial y no se modifica durante el juego.
- El estado runtime contiene los cambios de la sesion actual.
- La partida guardada contiene solo el progreso necesario para reconstruir los cambios persistentes.
- El CD se reserva principalmente para assets. Solo se considerara para configuracion si la medicion de RAM justifica cargar los datos bajo demanda.
- Los objetos persistentes deben tener identificadores estables; no depender unicamente de su posicion en un array que podria cambiar al editar el nivel.

## Pasos

### 1. Inventariar la configuracion y definir persistencia

- [x] Clasificar los datos actuales por nivel/room: dimensiones, orientacion, fondos, aberturas, objetos, enemigos y puertas.
- [x] Clasificar cada cambio como temporal (se reinicia al volver a entrar) o persistente (se conserva tras abandonar la room y tras cargar la partida).
- [x] Definir identificadores estables para reliquias, enemigos unicos, puertas y aberturas que puedan cambiar.
- [x] Definir limites y tamanos maximos para los datos runtime y los flags de progreso.

#### Inventario de configuracion actual

| Ambito | Datos definidos actualmente | Politica propuesta |
|---|---|---|
| Nivel | Nombre del tileset y de los fondos, puertas de entrada/salida y cantidad de rooms. | Configuracion base inmutable. La carga de texturas sigue siendo responsabilidad del gestor de niveles. |
| Room | Ancho/alto en tiles, orientacion, indices de fondos y geometria del borde. | Configuracion base inmutable; se copia o consulta para construir la room runtime. |
| Aberturas | Borde, posicion, tamano, estado `active` y destino (room/nivel/coordenadas). | Configuracion base mas estado de desbloqueo persistente solo cuando el diseno lo requiera. Un cambio que afecte tiles debe reconstruir geometria/colision. |
| Objetos | Tipo, posicion, color y datos de movimiento/estado de `MiscObject`. Incluye reliquias, velas, dinero y otros objetos. | Reliquias recogidas: persistentes. Velas, dinero y objetos de reaparicion: temporales. |
| Enemigos | Tipo, estado activo, posicion inicial/runtime, combate, animacion y proyectiles. | Enemigos comunes: se restablecen al volver a entrar. Enemigos unicos: persistir derrota solo si el nivel los define como unicos. |
| Puertas | Posicion, orientacion, activa/abierta, animacion y destino opcional. | La animacion/apertura durante una transicion es runtime temporal. Un desbloqueo permanente futuro debe tener su propio flag de progreso. |
| Geometria adicional | Plataformas, paredes y escaleras agregadas por los builders del nivel. | Mantener como generacion de geometria, separada de los datos de progreso. |

#### Comportamiento que debe preservarse o decidirse

- Los limites actuales son `LEVELS_COUNT = 8`, `LEVEL_MAX_ROOMS = 10`, 20 objetos (`ARRAY_TWENTY`), 12 enemigos (`MAX_ROOM_ENEMIES`) y hasta 4 aberturas por cada uno de los 4 bordes (`LEVEL_MAX_OPENINGS`). Las rooms configuradas actualmente son 10, 3, 1, 1, 1, 2, 1 y 1, respectivamente.
- En `level_manager_load_room`, los objetos tipo vela o superior se restablecen al estado inicial y se reactivan al entrar. El dinero (`MISC_CASH`) vuelve a convertirse en vela; la restauracion de su posicion tiene un TODO existente.
- Las reliquias se desactivan al recogerlas. Como `LEVELS_INFO` es hoy mutable y global, el cambio sobrevive a una recarga de room durante la sesion, pero todavia no se guarda en tarjeta de memoria.
- Todos los enemigos configurados se pasan por `enemy_reset` al cargar la room. Por tanto, incluso `ENEMY_IORI` reaparece actualmente al volver a entrar; clasificarlo como unico y persistente es una decision de diseno, no el comportamiento actual.
- Los zombies pueden tener reaparicion durante la misma estancia en la room. Ese comportamiento temporal no debe confundirse con una derrota persistente.
- Las aberturas activas determinan tanto los huecos al generar el borde como las transiciones. El hueco debe reconstruirse si cambia su estado despues de haber generado la room.
- El paso hacia la derecha de la room 10 del nivel 1 esta mencionado como TODO (obtener Vampire Killer o pagar 5,000), pero la abertura aun esta comentada; no existe una condicion activa que migrar.
- `main.c` aun no carga una partida: la opcion continuar usa temporalmente una posicion fija.

#### Identificadores y limites propuestos

- Cada elemento con progreso persistente tendra un `progress_id` explicito, asignado en los datos del nivel. El ID no se deriva del indice del array; mover o insertar un objeto no debe cambiar la identidad guardada.
- El ID cero significa "sin progreso persistente". Los IDs se validan al cargar y no se reutilizan para otro elemento en futuras versiones del nivel.
- Para un primer formato, el progreso puede representarse como un bitset de IDs globales. El maximo conservador actual es 20 objetos + 12 enemigos + 16 aberturas = 48 elementos por room, o 3,840 elementos en las 80 rooms maximas. Sumando hasta dos puertas configuradas por nivel son 3,856 elementos potenciales; reservar IDs del 1 al 4,095 permite representarlos en 512 bytes. El calculo no incluye posicion/atributos del jugador.
- Los arrays runtime existentes permanecen acotados por sus constantes actuales; no se propone asignacion dinamica. Si se agregan mas elementos persistentes que esos limites, se debe revisar el formato antes de ampliar las capacidades.
- Puertas, reliquias y enemigos solo reciben IDs persistentes si existe una regla de progreso permanente para ellos. No guardar estados transitorios como animacion, HP de enemigos comunes, proyectiles o dinero soltado temporalmente.

**Criterio de salida:** existe una lista clara de que se configura por defecto y que debe persistir.

### 2. Extraer la configuracion por nivel

- [x] Mover la tabla `LEVELS_INFO` fuera de `helpers/level/level_manager.c` a modulos por nivel, por ejemplo `world/level01_data.c` y `world/level02_data.c`.
- [x] Mantener la geometria procedimental de `world/level01.c` y los builders equivalentes separada de los datos de configuracion.
- [x] Registrar cada nivel mediante una tabla fija de referencias.
- [x] Actualizar el administrador para consultar la configuracion seleccionada mediante el registro.
- [x] Extraer los ocho niveles y comparar sus inicializadores con la tabla original.

**Nota sobre `const`:** los datos por nivel siguen siendo mutables temporalmente porque el gestor modifica `MiscObject` y `Enemy` dentro de la tabla para conservar el comportamiento actual entre visitas a rooms. Hacerlos `const` ahora exigiría duplicar esos arrays o cambiar el estado runtime. La conversion a configuracion inmutable se completa en el paso 3, al separar el estado mutable.

**Criterio de salida:** la extraccion no cambia dimensiones, fondos, colisiones, enemigos, objetos, puertas ni transiciones.

### 3. Introducir estado runtime y aplicacion de progreso

- [x] Crear estructuras de estado runtime separadas de la configuracion base.
- [x] Convertir la configuracion por nivel a `const` una vez que ningun sistema la modifique durante el juego.
- [x] Al cargar una room, inicializar su estado runtime desde la configuracion base.
- [x] Aplicar sobre ese estado los flags de progreso cargados en memoria.
- [x] Ajustar el reinicio actual de objetos y enemigos para que restablezca solo lo temporal y no reactive reliquias o enemigos unicos ya consumidos/derrotados.
- [x] Definir explicitamente el comportamiento de enemigos comunes y objetos que deben reaparecer.

**Resultado:** `level_manager` copia la configuracion constante a un buffer estatico de una sola room y ejecuta el juego sobre esa copia. El progreso usa IDs explicitos y un bitset de 512 bytes, con funciones para copiarlo al cargar o guardar una partida. La reliquia Vampire Killer ya tiene ID; los enemigos se vuelven persistentes solo si se les asigna uno. Actualmente Iori no tiene ID y sigue reapareciendo como antes. Los enemigos comunes, velas y otros objetos temporales conservan el reinicio existente.

**Limite de este paso:** el progreso vive solo en RAM y se aplica al construir la siguiente room. La integracion con tarjeta de memoria corresponde al paso 5; no se ha agregado guardado persistente en este cambio.

**Validacion:** la compilacion PSn00bSDK y la generacion de la imagen CD finalizaron correctamente. El ELF reporta 275,512 bytes de BSS; el buffer de room ocupa 2,572 bytes y el bitset de progreso 512 bytes. No se ejecuto una prueba en emulador.

**Criterio de salida:** salir y volver a entrar en una room conserva los cambios persistentes, sin alterar los comportamientos temporales existentes.

### 4. Aplicar cambios en tiempo real

- [x] Actualizar el estado runtime cuando el jugador obtiene una reliquia, derrota un enemigo unico o activa una abertura.
- [x] Hacer que la generacion del nivel y las comprobaciones de transicion consulten el estado efectivo, no solo la configuracion base.
- [x] Para cambios de abertura que afectan geometria o colisiones, reconstruir la room en un punto seguro del flujo.
- [x] Asegurar que un cambio en la room actual se refleje inmediatamente y que un cambio en otra room se aplique al entrar en ella.

**Resultado:** `level_manager_set_opening_active` permite cambiar una abertura por nivel, room, borde e indice. Si la room esta activa, actualiza el runtime y reconstruye su geometria preservando camara, fondos y puertas; si no esta activa, registra el cambio para aplicarlo al cargarla. Las aberturas de los bordes que generan geometria ya tienen IDs estables unicos; el `progress_id` de una abertura nueva tambien debe ser unico y no reutilizarse. Para aberturas, el flag significa que el estado difiere de `active` en la configuracion base; al volver al estado base se limpia el flag. La recoleccion de reliquias y la derrota de enemigos con `progress_id` ya actualizaban el progreso desde el paso 3.

**Seguridad del cambio:** no se permite cerrar una abertura mientras Many ocupa el espacio que se volveria solido. Tampoco se pueden cambiar aberturas de un borde omitido por `skip_border`, porque ese borde no tiene geometria que reconstruir. Las aberturas inactivas configuradas ya no disparan la transicion automatica a la room vecina.

**Validacion:** revision estatica confirma que los estados iniciales `active` no cambiaron y que, con el bitset inicialmente vacio, la geometria y las transiciones conservan su configuracion previa hasta que se invoque la nueva API. `git diff --check` paso. La compilacion no pudo ejecutarse desde CMake Tools porque no habia un preset de configuracion activo; no se pudo hacer una prueba en emulador.

**Criterio de salida:** un cambio de abertura se refleja tanto en el paso/transicion como en la geometria y colisiones correspondientes.

### 5. Definir e implementar el archivo de guardado

- [ ] Verificar las APIs de tarjeta de memoria disponibles en la version instalada de PSn00bSDK.
- [ ] Definir un formato compacto y versionado que incluya posicion/checkpoint, progreso del jugador y flags persistentes del mundo.
- [ ] Validar version, tamanos y rangos al cargar; manejar explicitamente datos invalidos, tarjeta ausente y errores de lectura/escritura.
- [ ] Integrar la carga en el flujo de continuar que actualmente tiene un TODO en `main.c`.
- [ ] Guardar en checkpoints/eventos importantes y desde el menu, no cada frame.

**Criterio de salida:** una partida guardada reconstruye el estado persistente sin serializar estructuras runtime completas ni punteros.

### 6. Medir RAM y decidir si cargar configuracion desde CD

- [ ] Medir el uso real de las tablas con el toolchain de PSn00bSDK y revisar el mapa de memoria.
- [ ] Considerar los arrays de tamano maximo de rooms, objetos y enemigos definidos en `helpers/level/level_manager.h`.
- [ ] Si el consumo es razonable, mantener la configuracion compilada y evitar lecturas adicionales del CD.
- [ ] Si la configuracion compromete el presupuesto de RAM, evaluar un formato compacto de datos y cargar solo el nivel necesario durante una transicion con pantalla de carga.
- [ ] Mantener el guardado de progreso en tarjeta de memoria: el CD no es almacenamiento de partidas.

**Criterio de salida:** la decision sobre CD se basa en mediciones, y cualquier carga desde disco ocurre fuera del juego activo.

### 7. Validar y cerrar la migracion

- [ ] Verificar que todas las rooms migradas conservan su topologia y comportamiento original.
- [ ] Probar una abertura desactivada y activada en runtime, incluyendo su geometria, colision y transicion.
- [ ] Probar que una reliquia recogida y un enemigo unico derrotado siguen desactivados al volver a entrar.
- [ ] Probar guardado, carga, continuar, checkpoint y datos de guardado invalidos.
- [ ] Verificar que enemigos comunes y objetos temporales reaparecen cuando corresponde.
- [ ] Compilar con el toolchain PSn00bSDK y probar en un emulador compatible; registrar cualquier comportamiento no validado en hardware real.

## Archivos relacionados actualmente

- `helpers/level/level_manager.c`: estado runtime/progreso, carga de rooms, cambios de aberturas y transiciones.
- `helpers/level/level_manager.h`: tipos, limites de progreso y API de niveles/rooms.
- `helpers/level/level_generator.c` y `helpers/level/level_generator.h`: generacion de geometria y estructura de aberturas.
- `world/level_config.c` y `world/level_config.h`: registro fijo de configuraciones.
- `world/levelNN_data.c`: datos inmutables de cada nivel y sus IDs persistentes.
- `world/level01.c` y `world/level01.h`: geometria procedimental actual del nivel 1.
- `gameplay/misc.h`: tipos y estado de objetos/reliquias.
- `main.c`: flujo inicial y punto pendiente para continuar una partida.

## Orden recomendado

Completar primero los pasos 1 y 2 para dejar clara la separacion de datos y verificar que no haya regresiones. Luego implementar estado runtime y cambios en tiempo real (pasos 3 y 4), y finalmente persistencia y medicion/decision de CD (pasos 5 y 6). El paso 7 valida el conjunto y debe repetirse despues de cada migracion importante.
