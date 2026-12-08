# Plan: interaccion y dialogos con NPCs

## Objetivo

Permitir que Many inicie conversaciones con NPCs cercanos mediante una pulsacion explicita, mostrar dialogos de varias lineas en un banner superior con el nombre y retrato de quien habla, y reanudar el gameplay al terminar la conversacion.

## Estado actual y alcance

- Oziel ya esta representado como `ENEMY_OZIEL` dentro de `LEVEL_DATA.enemies`; su inicializacion, actualizacion, renderizado y carga de texturas pasan por el sistema general de enemigos.
- `EVENT_BANNER_CONVERSATION` ya existe, pero el banner actualmente solo almacena titulo/subtitulo, no dibuja retratos y se cierra con la primera pulsacion de `PAD_CROSS`.
- El bucle de gameplay ya detiene la actualizacion de Many mientras un banner esta activo. La interaccion debe integrarse sin interferir con aperturas, transiciones ni eventos existentes.
- Este trabajo cubre la interaccion y presentacion de dialogos. No incluye guardado de progreso de conversaciones, opciones de dialogo ramificadas ni cambios de mapa.

## Principios de diseno

- No reutilizar `BorderOpening` para NPCs: sus datos y activacion automatica representan otra responsabilidad.
- Mantener inicialmente a Oziel dentro de la lista de entidades existente y tratarlo como no hostil; no duplicar su posicion o renderizado en un segundo sistema.
- Separar la deteccion de proximidad, la seleccion de dialogo y el dibujado del banner.
- Usar una pulsacion nueva de `PAD_CROSS` para iniciar y avanzar el dialogo. Estar en el area de interaccion no debe iniciarlo automaticamente.
- Mantener dialogos y limites estaticos; evitar asignaciones dinamicas durante el gameplay.
- El banner recibe un identificador de retrato, no una copia de textura ni un puntero a un recurso temporal.

## Pasos

### 1. Definir los datos de interaccion

- [x] Definir un limite fijo para NPCs interactuables por room, o documentar que el MVP consulta directamente los enemigos configurados.
- [x] Identificar que tipos pueden hablar; inicialmente, `ENEMY_OZIEL`.
- [x] Definir una zona de interaccion en coordenadas del mundo y comprobarla usando el centro de Many y la posicion/hitbox del NPC.
- [x] Definir una seleccion determinista si mas de un NPC esta dentro del alcance (por ejemplo, el NPC elegible mas cercano).
- [x] Asociar cada NPC con un identificador de dialogo y un identificador de retrato sin agregar campos especificos de conversacion a todos los enemigos, salvo que la implementacion demuestre que es necesario.

**Criterio de salida:** un NPC elegible puede identificarse en alcance sin iniciar por si solo una conversacion ni alterar las zonas de `BorderOpening`.

### 2. Implementar la deteccion y el inicio de interaccion

- [x] Agregar una consulta acotada al cuarto actual que encuentre el NPC elegible cercano a Many.
- [x] Ejecutar la consulta una vez por frame desde el bucle de gameplay, usando coordenadas enteras del mundo.
- [x] Mostrar una indicacion de interaccion solo cuando haya un NPC elegible y el banner este libre.
- [x] Iniciar el dialogo unicamente cuando se detecte la pulsacion nueva de `PAD_CROSS`.
- [x] Evitar que la misma pulsacion que inicia el dialogo tambien avance su primera linea.
- [x] Bloquear la interaccion si hay un banner, una animacion de abertura o una transicion activa.
- [x] Verificar que Oziel no inflija dano por contacto, no reciba ataques de Many y no se comporte como enemigo hostil durante una conversacion.

**Criterio de salida:** acercarse a Oziel muestra la indicacion, y solo una pulsacion valida inicia la conversacion; fuera del alcance no se puede interactuar.

### 3. Extender el estado y la API del banner

- [x] Introducir una estructura estatica para la conversacion activa: ID del dialogo, indice de linea, nombre del hablante, ID del retrato y texto actual.
- [x] Agregar una API explicita para iniciar una conversacion, separada del trigger de eventos temporizados.
- [x] Definir datos de dialogo estaticos y acotados, con terminacion y longitudes de texto seguras.
- [x] Cambiar `EVENT_BANNER_CONVERSATION` para que `PAD_CROSS` avance a la siguiente linea y cierre solo al finalizar.
- [x] Permitir cerrar con un boton alternativo solo si se define como comportamiento del juego; no usar la misma entrada para descartar accidentalmente la conversacion.
- [x] Mantener intactos el temporizador y el comportamiento de los banners de relic, level-up, life-up y mensajes que no sean conversaciones.

**Criterio de salida:** una conversacion de varias lineas avanza una linea por pulsacion y termina de forma explicita sin cambiar los demas banners.

### 4. Dibujar dialogo y retrato en la parte superior

- [x] Ajustar el marco de conversacion a la zona superior de la pantalla y reservar espacio estable para el retrato.
- [x] Renderizar el retrato segun el ID del hablante, sin hacer que el estado del banner posea o copie texturas TIM.
- [x] Reutilizar la textura de rostro de Oziel cargada por su modulo; definir un punto de acceso de renderizado de retratos que mantenga clara la dependencia entre UI y gameplay.
- [x] Ajustar el area de texto para que el nombre y las lineas no se superpongan con el retrato ni excedan el marco.
- [x] Definir el comportamiento para texto largo: dividirlo en lineas/paginas dentro de limites fijos o rechazarlo en validacion de datos; no truncarlo silenciosamente.
- [x] Mostrar una indicacion visual de que `PAD_CROSS` avanza el dialogo, distinta de la indicacion de cerrar mensajes simples.

**Criterio de salida:** el banner superior presenta texto legible y el retrato correcto durante toda la conversacion, sin cargar texturas cada frame.

### 5. Integrar el ciclo de gameplay

- [x] Dar prioridad a la actualizacion del banner activo para que solo procese el dialogo mientras esta abierto.
- [x] Suprimir movimiento, ataques, daño por contacto, pausa y transiciones mientras la conversacion este activa.
- [x] Al finalizar, limpiar el estado de interaccion y reanudar el gameplay en el mismo cuarto.
- [x] Evitar que permanecer junto al NPC reinicie automaticamente el dialogo; exigir una nueva pulsacion para volver a hablar.
- [x] Confirmar que salir del cuarto durante una conversacion no es posible y que los mensajes de abertura siguen teniendo su comportamiento actual.

**Criterio de salida:** empezar y terminar una conversacion no deja a Many bloqueado ni dispara eventos de sala por error.

### 6. Validar e incorporar mas NPCs

- [ ] Probar interaccion dentro y fuera del alcance, pulsacion nueva frente a boton mantenido, dialogo de una y varias lineas, retrato y reanudacion del juego.
- [ ] Probar concurrencia con mensajes, aperturas, pausa, ataques y transiciones.
- [ ] Compilar con el toolchain de PSn00bSDK y revisar memoria estatica adicional y warnings.
- [ ] Probar en emulador la posicion del banner, lectura del texto y renderizado del retrato.
- [ ] Agregar un segundo NPC solo despues de validar el flujo con Oziel; usar el resultado para decidir si hace falta una tabla de NPCs separada de `Enemy`.

**Criterio de salida:** la interaccion funciona en PS1/emulador y el camino para agregar otro NPC no requiere duplicar el flujo del juego.

## Archivos relacionados

- `gameplay/enemy.c` y `gameplay/enemy.h`: despacho y representacion actual de Oziel como entidad del cuarto.
- `gameplay/oziel.c` y `gameplay/oziel.h`: recursos, estado, renderizado del personaje y retrato.
- `helpers/level/level_manager.c` y `helpers/level/level_manager.h`: consulta de entidades/room y coordinacion con el estado del nivel.
- `world/level01_data.c`: instancia actual de Oziel en la room 3 del nivel 1.
- `ui/gameplay.c`: deteccion de entrada, prioridad de eventos y pausa/reanudacion del gameplay.
- `ui/event_banner.c` y `ui/event_banner.h`: estado, avance y renderizado de mensajes y conversaciones.
- `engine/input.c` y `engine/input.h`: semantica de botones mantenidos y pulsaciones nuevas.

## Orden recomendado

Completar primero el modelo y la deteccion del NPC (pasos 1 y 2), luego el estado multi-linea del banner (paso 3), y finalmente retrato e integracion en el bucle (pasos 4 y 5). Validar el caso de Oziel antes de ampliar el modelo para mas NPCs (paso 6).
