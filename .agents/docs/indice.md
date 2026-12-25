# Castlemanya — Documentación de mecanismos del juego

Esta carpeta documenta cómo está construido el juego a partir del código real del proyecto
(`main.c`, `engine/`, `gameplay/`, `graphics/`, `helpers/`, `ui/`, `world/`). Cada archivo
explica un mecanismo, los módulos que participan y cómo se conectan entre sí.

> Todos los datos aquí descritos provienen de leer el código fuente. Algunas tareas están
> pendientes o solo parciales y se indican explícitamente en cada documento.

## Documentos

| Documento | Mecanismo |
|---|---|
| [arquitectura-general.md](arquitectura-general.md) | Arranque, máquina de estados, bucle principal, mapa de módulos y dependencias. |
| [configuracion-de-niveles.md](configuracion-de-niveles.md) | Datos de niveles/salas, registro, geometría procedimental, paredes, plataformas, escaleras, fondos. |
| [generador-de-niveles-y-colisiones.md](generador-de-niveles-y-colisiones.md) | Tilemap, colisiones, movimiento del jugador, render de tiles, cámara. |
| [puertas-dinamicas.md](puertas-dinamicas.md) | Puertas animadas entre niveles, transiciones automáticas. |
| [aberturas-y-transiciones.md](aberturas-y-transiciones.md) | Huecos en bordes, transiciones entre salas, aperturas dinámicas con animación. |
| [sistema-de-guardado-y-progreso.md](sistema-de-guardado-y-progreso.md) | `LevelProgress`, persistentes, partida nueva/continuar y estado de guardado. |
| [mecanismo-de-eventos.md](mecanismo-de-eventos.md) | Reglas declarativas, hechos, condiciones, acciones y estados. |
| [combate-jugador-y-enemigos.md](combate-jugador-y-enemigos.md) | Estados y movimiento de Many, combate, daño, experiencia, reliquias. |
| [enemigos-y-muerte.md](enemigos-y-muerte.md) | Tipos de enemigos, IA, proyectoiles, muerte animada y bloqueo de jefe. |
| [npc-y-dialogos.md](npc-y-dialogos.md) | Interacción con NPCs, diálogos por líneas y banner de conversación. |
| [banner-de-eventos.md](banner-de-eventos.md) | Avance de mensajes, level up, reliquia, life up y conversación. |
| [musica-y-efectos-de-sonido.md](musica-y-efectos-de-sonido.md) | SFX en SPU (VAG), música XA desde CD, pausa/reanudación y loop. |
| [renderizado-y-pantalla.md](renderizado-y-pantalla.md) | Doble buffer, GPU, orden de dibujo (Z), fade, utilidades de UI. |
| [carga-de-recursos-desde-cd.md](carga-de-recursos-desde-cd.md) | `cd_loader`, loader de pantalla, TIM/TILESET/fondos/audio. |
| [flujo-de-juego-y-game-over.md](flujo-de-juego-y-game-over.md) | Menú, partida nueva/continuar, pausa y game over. |
| [input-y-controles.md](input-y-controles.md) | Lectura del pad, botones mantenidos/nuevos e historial para combos. |

## Visión de conjunto (cómo se entrelazan los módulos)

```
main.c
 ├─ ui/menu.c ───────────── menu_display()  -> GameState
 ├─ ui/gameplay.c ───────── gameplay_main(level*, room*)
 │    ├─ gameplay/event_system.c ── reglas estáticas ──> level_progress (bitset)
 │    ├─ gameplay/enemy.c ───────── despacho IA/muerte por tipo de enemigo
 │    ├─ gameplay/npc.c ─────────── alcance NPC, diálogos -> ui/event_banner.c
 │    ├─ helpers/level/level_manager.c
 │    │     ├─ helpers/level/level_generator.c (tiles, colisión, render, cámara)
 │    │     ├─ helpers/level/level_progress.h  (bitset de progreso)
 │    │     ├─ world/level_config.c ── world/levelNN_data.c (config const)
 │    │     └─ world/level01..07.c  (builders procedurales)
 │    ├─ graphics/door.c ─────────── puertas animadas
 │    ├─ engine/audio.c ──────────── SFX (SPU) y música XA (CD)
 │    └─ engine/input.c ──────────── botones mantenidos/nuevos
 ├─ ui/pause_menu.c
 └─ engine/loader.c, engine/cd_loader.c, graphics/graphic.c
```

### Puntos clave de la arquitectura

- **Datos inmutables + estado runtime.** La configuración de cada nivel vive en
  `world/levelNN_data.c` como `const LEVEL_WORLD`. Al cargar una sala, `level_manager`
  copia la configuración de esa sala a un buffer estático (`s_current_room_data`) y juega
  sobre esa copia.
- **Progreso en un bitset** de 512 bytes (`LevelProgress`, IDs 1..4095) gestionado por
  `level_manager` y consultado por el sistema de eventos, NPCs, objetos y aberturas.
- **Hechos reactivos.** El sistema de eventos no se evalúa cada frame: los sistemas emiten
  `GameEventFact` cuando ocurre algo (entrar a sala, derrotar enemigo, recoger objeto, cerrar
  mensaje, cerrar conversación) y las reglas se evalúan solo entonces.
- **El render ocurre en `ui/gameplay.c`**: `gameplay_render_room` actualiza cámara, dibuja
  el nivel, Many, entidades y banner, y presenta el frame (`graphic_display`).
- **Casi todo es aritmética entera / punto fijo** (posiciones de Many con Q8, velocidades,
  interpolación de color Q8) para respetar el hardware PS1.

## Convenciones usadas en los documentos

- Nombres de archivos y símbolos exactamente como aparecen en el código.
- `[todo]` o notas marcadas explícitamente indican comportamiento incompleto o pendiente
  detectado en el código o en los planes de `.agents/plans/`.
- Los valores numéricos (duraciones, límites, coordenadas) son los que figuran en el código
  en el momento de esta documentación.
