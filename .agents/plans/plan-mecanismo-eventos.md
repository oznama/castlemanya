# Plan: mecanismo de eventos dinámicos

## Objetivo
Crear un sistema declarativo de eventos que permita combinar condiciones y acciones del juego sin implementar lógica especial para cada caso. El sistema cubrirá, entre otros ejemplos, ocultar a Oziel después de reconocer el mensaje de una abertura y habilitar una poción tras derrotar a todos los murciélagos indicados de una sala.

## Principios de diseño

- Definir eventos y sus condiciones en datos estáticos; evitar asignación dinámica durante el juego.
- Mantener límites explícitos para eventos, condiciones, acciones y estado persistente.
- Usar `LevelProgress` para los flags persistentes y ampliar el formato de progreso solo si se necesitan contadores.
- Identificar las entidades y aberturas con IDs estables; no depender únicamente de índices que podrían cambiar al editar los datos del nivel.
- Procesar eventos al ocurrir hechos relevantes, no evaluar todas las reglas cada frame.
- Hacer que las acciones sean idempotentes y reaplicables al cargar una sala.
- Separar la definición de reglas del estado runtime de cada sala.

## Pasos

### 1. Definir hechos y puntos de emisión

- [x] Definir los hechos que puede emitir el juego: entrada a sala, reconocimiento de mensaje de abertura, muerte de enemigo y recolección de objeto.
- [x] Emitir el hecho de entrada a sala una vez completada la transición.
- [x] Emitir el reconocimiento del mensaje al cerrarse con `PAD_CROSS`, no cuando aparece el banner.
- [x] Asociar el banner de mensaje con el ID estable de la abertura que lo originó.
- [x] Emitir el hecho de muerte solo cuando el sistema de combate confirma la muerte, una sola vez por enemigo.
- [x] Emitir el hecho de recolección cuando Many recoge el objeto.
**Criterio de salida:** cada hecho incluye información suficiente para identificar su origen —por ejemplo, nivel, sala e ID de entidad— y no se duplica accidentalmente.

### 2. Diseñar la definición estática de eventos

- [x] Definir estructuras acotadas para eventos, condiciones y acciones.
- [x] Permitir varias condiciones AND y grupos alternativos OR, o documentar un alcance inicial limitado a AND.
- [x] Incluir identificador estable, política de ejecución única o repetible y condición de persistencia.
- [x] Definir predicados iniciales: hecho ocurrido, flag activo y todas las entidades de un conjunto derrotadas.
- [x] Definir acciones iniciales: establecer flag, ocultar/mostrar entidad, habilitar objeto y completar otro evento.
- [x] Validar índices, IDs y límites al inicializar o cargar cada nivel.
**Criterio de salida:** los dos ejemplos pueden expresarse en datos, sin añadir bifurcaciones específicas a combate o al gestor de niveles.

### 3. Implementar estado y evaluación

- [x] Mantener una tabla fija de eventos y un estado runtime acotado.
- [x] Evaluar las reglas afectadas al recibir un hecho; evitar barrer todas las reglas cada frame.
- [x] Registrar la finalización de eventos de una sola ejecución para impedir que sus acciones se repitan.
- [x] Persistir los flags necesarios mediante `LevelProgress`.
- [x] Para contar enemigos, asignar IDs estables a cada enemigo participante y registrar su derrota individual. Así se comprueba que murieron los seis murciélagos configurados, no solo que se acumularon seis muertes contando respawns.
- [x] Si se requieren contadores persistentes para futuras reglas, definir su límite y añadirlos al formato de guardado de manera versionada.
**Criterio de salida:** los eventos se evalúan una sola vez por hecho relevante y su estado sobrevive a los cambios de sala que correspondan.

### 4. Aplicar las acciones en runtime y al cargar salas

- [x] Implementar la acción para ocultar a Oziel en nivel 1, sala 3 cuando se reconoce el mensaje de la abertura identificada en nivel 1, sala 4.
- [x] Aplicar el flag de Oziel al cargar la sala para que siga oculto al volver a entrar.
- [x] Reservar o definir un espacio de objeto para `MISC_POTION` en nivel 2, sala 1.
- [x] Habilitar la poción cuando se hayan derrotado los seis enemigos configurados como parte de la condición.
- [x] Persistir tanto la disponibilidad como la recolección de la poción para que no reaparezca después de recogerla.
- [x] Aplicar las acciones dirigidas a otras salas al cargarlas, sin modificar la configuración base del nivel.
**Criterio de salida:** las acciones funcionan en la sala actual y se reconstruyen correctamente al abandonarla, volver a entrar o cargar una partida.

### 5. Integrar el banner y los emisores de hechos

- [x] Pasar la identidad de la abertura desde `level_manager_update_opening_activations` hasta el banner.
- [x] Añadir una notificación explícita al cerrar un mensaje, o una API equivalente, para emitir el hecho de reconocimiento.
- [x] Definir “leído” como “el banner estuvo disponible para mostrarse y Many lo cerró con `PAD_CROSS`”.
- [x] Conectar la confirmación de muerte con el evento antes de que se pierda la identidad del enemigo.
- [x] Conectar el cambio de sala con el emisor de entrada a sala.
- [x] Confirmar que cerrar mensajes antes de que terminen de abrirse no registra una lectura válida, si esa es la definición deseada.
**Criterio de salida:** el sistema puede distinguir entre mostrar el mensaje y que el jugador lo haya reconocido.

### 6. Validar y medir

- [x] Probar que Oziel se mantiene visible antes de reconocer el mensaje y se oculta después, incluso al volver a la sala 3.
- [x] Probar que la poción no aparece antes de derrotar a los seis murciélagos y aparece al derrotarlos.
- [x] Probar muertes parciales, salida y reingreso a la sala, y recolección de la poción.
- [ ] Probar dos eventos encadenados y reglas con más de una condición.
- [ ] Probar IDs o índices inválidos y límites máximos con errores explícitos.
- [ ] Compilar con PSn00bSDK y revisar el tamaño del estado estático.
- [ ] Probar en emulador las transiciones, el banner y los drops.
**Criterio de salida:** los ejemplos y las reglas combinadas funcionan de forma determinista sin regresiones en banners, combate ni carga de salas.

## Archivos relacionados

- `helpers/level/level_manager.c` y `helpers/level/level_manager.h`: progreso, carga de salas, entidades y aberturas.
- `helpers/level/level_generator.h`: estructura e identidad de las aberturas.
- `ui/gameplay.c`: transición entre salas y emisión del mensaje de abertura.
- `ui/event_banner.c` y `ui/event_banner.h`: ciclo de vida y cierre del banner.
- `gameplay/enemy.h`: identidad de enemigos y datos por entidad.
- `gameplay/misc.h`: objetos y estado de los drops.
- `world/level01_data.c` y `world/level02_data.c`: configuración de los dos ejemplos.
- El módulo de guardado, cuando se implemente: persistencia versionada del progreso.

## Orden recomendado
Primero definir IDs estables, hechos y el formato de reglas (pasos 1 y 2). Después implementar evaluación y persistencia (paso 3), conectar acciones y emisores (pasos 4 y 5), y cerrar con validación en PSn00bSDK y emulador (paso 6).