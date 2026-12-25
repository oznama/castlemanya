# Plan: pantalla de configuración del juego

## Estado de implementación

- [x] Configuración global estática para dificultad y lenguaje.
- [x] Ajustes alternados dentro del mismo ciclo del menú principal.
- [x] Dificultad aplicada al daño recibido por Many.
- [x] Selección de diálogos educados o groseros.
- [x] Selección del nivel y habitación de inicio.
- [x] Integración con CMake.
- [x] Compilación PSn00bSDK y generación de imagen CD.
- [ ] Prueba visual y funcional en emulador.

La configuración permanece en memoria durante la ejecución. La persistencia en Memory Card sigue fuera del alcance de esta implementación.

## Objetivo

Implementar los ajustes dentro del menú principal, sin cambiar de estado ni recargar música o recursos:

- **Dificultad:** `Normal` por defecto y `Sober` como modo difícil.
- **Lenguaje:** `Educado` por defecto y `Grosero`.

La dificultad debe alterar el juego con el menor impacto posible sobre los sistemas existentes. El lenguaje seleccionará entre dos variantes de cada diálogo de NPC sin cambiar sus identificadores, eventos ni efectos narrativos.

## Estado actual

- `GAME_STATE_SETTINGS` existe en `engine/game_state.h`, pero no se usa para abrir settings.
- La opción `CONFIGURACION` alterna la visibilidad del contenido dentro de `ui/menu.c`.
- `main.c` mantiene una única llamada a `menu_display()` por cada visita al menú.
- Los diálogos de NPC están definidos como arreglos estáticos en `gameplay/npc.c`.
- El daño recibido por Many pasa por `many_take_damage()` en `gameplay/many.c`.
- No existe actualmente un módulo de configuración global ni persistencia de estos ajustes.

## Alcance

Se incluirá:

- Pantalla de configuración accesible desde el menú principal.
- Navegación y modificación de los dos valores mediante el mando.
- Estado global estático y acotado para ambos ajustes.
- Aplicación de la dificultad sobre el daño recibido por el jugador.
- Selección de diálogos educados o groseros.
- Inicialización con los valores predeterminados.
- Integración con CMake.
- Validación de compilación y pruebas estáticas.

No se incluirá en esta etapa:

- Guardado de configuración en Memory Card.
- Modificaciones a la inteligencia de los enemigos.
- Localización completa de menús y otros textos.
- Nuevos recursos gráficos o audio.

Los ajustes de inicio omiten niveles sin habitaciones configuradas. Al cambiar de nivel, la habitación vuelve a `1`; la selección de habitación se limita al total definido para ese nivel.

## Diseño recomendado

### 1. Crear el estado global de configuración

Crear:

- `engine/game_settings.h`
- `engine/game_settings.c`

Definir enumeraciones compactas:

```c
typedef enum
{
    GAME_DIFFICULTY_NORMAL = 0,
    GAME_DIFFICULTY_HARD
} GameDifficulty;

typedef enum
{
    GAME_LANGUAGE_POLITE = 0,
    GAME_LANGUAGE_RUDE
} GameLanguage;
```

API propuesta:

```c
void game_settings_reset(void);

GameDifficulty game_settings_get_difficulty(void);
void game_settings_set_difficulty(GameDifficulty difficulty);

GameLanguage game_settings_get_language(void);
void game_settings_set_language(GameLanguage language);

uint16_t game_settings_apply_damage(uint16_t damage);
```

El almacenamiento será estático. No se utilizará memoria dinámica.

Inicializar el módulo una sola vez al arrancar:

- Dificultad: `Normal`.
- Lenguaje: `Educado`.

Los setters deben validar los valores recibidos y no aceptar enumeraciones fuera de rango.

**Criterio de salida:** todos los sistemas pueden consultar o modificar la configuración mediante una API estable, con valores predeterminados conocidos.

### 2. Implementar Settings dentro del menú principal

Modificar:

- `ui/menu.h`
- `ui/menu.c`

Mantener el ciclo, assets, controlador y audio dentro de `menu_display()`. Un indicador local selecciona si se dibuja el menú principal o la configuración.

La pantalla mostrará dos filas:

```text
DIFICULTAD   NORMAL / SOBER
LENGUAJE     EDUCADO / GROSERO
```

Controles propuestos:

- `PAD_UP` / `PAD_DOWN`: seleccionar la opción.
- `PAD_LEFT` / `PAD_RIGHT`: alternar el valor seleccionado.
- `PAD_CROSS`: confirmar o alternar el valor actual.
- `PAD_CIRCLE` o `PAD_START`: volver al menú principal.

La implementación reutilizará:

- Inicialización de entrada existente.
- Música y efectos de cursor, confirmación y cancelación del menú.
- Fondo principal.
- Funciones de fade, texto y rectángulos del renderer.
- Animación del selector basada en enteros.

El cambio de cada valor se aplicará inmediatamente mediante los setters de `game_settings`. No habrá estructuras temporales duplicadas ni asignaciones dinámicas.

**Criterio de salida:** se pueden navegar y cambiar ambas opciones, y después regresar al menú principal sin iniciar una partida.

### 3. Conectar la sección desde el menú

Seleccionar `CONFIGURACION` cambia la visibilidad dentro de `menu_display()` sin devolver un estado, salir del bucle ni llamar otra vez a `audio_play_menu_music()`.

Llamar a `game_settings_reset()` durante la inicialización única del programa, antes del bucle principal de estados.

Volver de settings no debe:

- Reiniciar el progreso.
- Iniciar gameplay.
- Restaurar HP/MP.
- Modificar nivel o room actuales.

**Criterio de salida:** seleccionar `CONFIGURACION` muestra la pantalla y salir vuelve al menú principal.

## Elección de implementación para la dificultad

### Opción recomendada: modificar el daño recibido

Aplicar la dificultad dentro de `many_take_damage()`, que centraliza el daño recibido desde enemigos, proyectiles y peligros del escenario.

Conversión propuesta:

```c
uint16_t game_settings_apply_damage(uint16_t damage)
{
    if (game_difficulty == GAME_DIFFICULTY_HARD)
        return damage + (damage / 2);

    return damage;
}
```

Uso:

```c
damage = game_settings_apply_damage(damage);
```

Comportamiento:

- `Normal`: conserva exactamente el daño actual.
- `Sober`: incrementa el daño recibido un 50 %.
- El daño mínimo actual después de defensa se preserva.

Se utilizará aritmética entera apta para PSX. Antes de aumentar el daño, se debe evitar desbordamiento del tipo `uint16_t`; como alternativa se puede trabajar con `uint32_t` y limitar al máximo representable.

### Motivo de la elección

Esta opción es la más sencilla y afecta menos al código existente porque:

- Centraliza el cambio en un único punto.
- No modifica valores de cada enemigo.
- No cambia tiempos, detección, reacción ni estados de IA.
- Afecta de forma consistente a contacto, proyectiles y daños ambientales.
- Mantiene el comportamiento original en dificultad `Normal`.
- Añade un coste de CPU insignificante.
- No requiere nuevas estructuras ni memoria dinámica.

Modificar HP enemigo, daño base individual o IA implicaría tocar varios módulos y recalibrar comportamientos completos.

**Criterio de salida:** `Sober` incrementa el daño recibido y `Normal` conserva exactamente el balance anterior.

### 4. Preparar los diálogos educados y groseros

Mantener el identificador del diálogo como identidad narrativa. Cada definición tendrá dos arreglos de líneas:

```c
typedef struct
{
    NpcDialogId id;
    const ConversationLine *polite_lines;
    const ConversationLine *rude_lines;
    uint8_t line_count;
} NpcDialogDefinition;
```

Si una variante tiene una cantidad distinta de líneas, la definición deberá almacenar también sus dos contadores:

```c
uint8_t polite_line_count;
uint8_t rude_line_count;
```

En `npc_start_conversation()` se seleccionará el arreglo una sola vez según `game_settings_get_language()`.

Esto permite:

- Preservar `dialog_id`, retratos, progresión y eventos.
- Cambiar el lenguaje sin duplicar lógica de NPC.
- Aplicar el ajuste al iniciar cada conversación.
- Evitar ternarias repetidas sobre cada línea mostrada.

Los textos actualmente presentes en `gameplay/npc.c` se tratarán como variante `Grosero`. Se deben crear las variantes `Educado` conservando el mismo significado de progresión.

Para diálogos que no necesiten cambios de tono, se puede reutilizar el mismo arreglo en ambas variantes sin duplicarlo.

**Criterio de salida:** el ajuste cambia el contenido visible, pero no altera el flujo, los eventos ni las recompensas.

### 5. Integrar archivos y dependencias

Agregar `engine/game_settings.c` a `CMakeLists.txt`.

Incluir `game_settings.h` solo en módulos que lo consuman:

- `main.c`: inicialización.
- `ui/menu.c`: lectura y escritura desde la pantalla.
- `gameplay/many.c`: aplicación de dificultad.
- `gameplay/npc.c`: selección de idioma de diálogo.

Evitar dependencias desde `engine/game_settings` hacia módulos de gameplay o UI.

**Criterio de salida:** el módulo es independiente, enlaza con el ejecutable PSn00bSDK y no crea ciclos de dependencia.

### 6. Añadir validaciones

Validar la configuración en los límites públicos:

- Un valor de dificultad inválido no debe cambiar la configuración.
- Un lenguaje inválido no debe cambiar el arreglo de diálogos seleccionado.
- El daño no debe desbordar al aplicar el multiplicador.
- La sección de settings debe tolerar entradas mantenidas sin cambiar opciones repetidamente.
- Los diálogos deben usar un arreglo y contador de líneas emparejados correctamente.

Si el proyecto dispone de pruebas de host, añadir pruebas unitarias pequeñas para:

- Valores predeterminados.
- Aplicación de daño en `Normal`.
- Aplicación de daño en `Sober`.
- Saturación y valores inválidos.
- Selección del arreglo de idioma.

No introducir infraestructura nueva de pruebas únicamente para esta funcionalidad.

**Criterio de salida:** los casos límite están cubiertos o documentados según las capacidades actuales de prueba del proyecto.

### 7. Validación manual y compilación

Verificar:

- Las tres opciones del menú conservan su comportamiento anterior.
- `CONFIGURACION` entra en settings.
- El selector se mueve con arriba y abajo.
- Los valores se alternan con izquierda/derecha sin repetirse por una pulsación mantenida.
- `Normal` y `Educado` aparecen seleccionados al iniciar.
- Se puede regresar al menú con `CIRCLE` o `START`.
- `Normal` mantiene el daño previo.
- `Sober` incrementa el daño recibido.
- `Grosero` muestra los textos originales.
- `Educado` muestra las variantes nuevas.
- Los eventos de conversación reconocen los mismos `dialog_id`.
- Los cambios de lenguaje no repiten ni omiten compras, progresión o banderas.
- La compilación PSn00bSDK termina sin warnings nuevos.
- La pantalla es legible y estable en emulador compatible.

No afirmar prueba en emulador o hardware si no se ejecutó.

## Orden de implementación recomendado

1. Crear `engine/game_settings.c` y `engine/game_settings.h`.
2. Inicializar la configuración desde `main.c`.
3. Implementar la visibilidad alternativa de settings en `menu_display()`.
4. Mantener `main.c` fuera del cambio de contenido de settings.
5. Aplicar el multiplicador de daño en `many_take_damage()`.
6. Duplicar/seleccionar las tablas de diálogos según lenguaje.
7. Agregar el archivo al build.
8. Compilar y corregir warnings o errores.
9. Probar navegación, dificultad y diálogos en emulador.

## Archivos previstos

### Nuevos

- `engine/game_settings.h`
- `engine/game_settings.c`

### Modificados

- `main.c`
- `ui/menu.h`
- `ui/menu.c`
- `gameplay/many.c`
- `gameplay/npc.c`
- `CMakeLists.txt`

## Consideraciones de memoria

- Una sola instancia estática almacena los dos ajustes.
- Los valores se representan con enums compactos.
- No se crean strings dinámicos.
- Los textos de ambos modos residen como datos estáticos ROM/RAM según el enlazado existente.
- No se modifica el tamaño de `Enemy` ni de estructuras de room.
- Si la memoria de los diálogos duplicados resulta relevante, se priorizará reutilizar líneas compartidas o usar sustituciones acotadas, sin introducir carga desde CD durante conversaciones.

## Riesgos

- El aumento del 50 % puede volver demasiado difícil algunos encuentros; requiere prueba de balance en emulador.
- Las variantes de diálogo deben conservar la longitud máxima aceptada por el banner.
- Las líneas largas no deben truncarse silenciosamente.
- Si `PAD_START` se mantiene al entrar en settings, debe tratarse con la misma semántica de pulsación nueva que usa el menú.
- Los setters inválidos no deben alterar silenciosamente a un valor no reconocido.

## Decisión sobre persistencia

Los ajustes se conservarán durante la ejecución y volverán a sus predeterminados al reiniciar el ejecutable. La persistencia en Memory Card se debe implementar junto con el formato de guardado general del plan de configuración y guardado, no duplicando un sistema separado para estos dos valores.
