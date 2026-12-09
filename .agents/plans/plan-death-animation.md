# Plan: animaciones de muerte de enemigos

## Objetivo

Reproducir una animación al derrotar enemigos: sus sprites propios cuando estén disponibles y, de lo contrario, un efecto repetido de flamas. Las muertes de jefe bloquean a Many durante la secuencia; las demás no.

## Pasos

### 1. Añadir estado y categoría de muerte
- [x] En [`gameplay/enemy.h`](../../gameplay/enemy.h), agregar un indicador de animación de muerte propia, estado y temporizadores de muerte, además de una categoría que distinga enemigos normales, subenemigos y jefes.
- [x] Inicializar estos campos en las rutinas de configuración de enemigos.
- [x] En [`gameplay/iori.c`](../../gameplay/iori.c), marcar a Iori con animación propia y categoría de jefe.

### 2. Separar la muerte visual del combate
- [x] En [`gameplay/enemy.c`](../../gameplay/enemy.c) y [`helpers/level/level_manager.c`](../../helpers/level/level_manager.c), permitir que un enemigo derrotado siga actualizando y dibujando su muerte, pero ya no ataque, reciba golpes ni inflija daño.
- [x] Registrar experiencia, eventos y progreso al momento de la derrota. Aplazar la eliminación visual —incluido cambiar a `ENEMY_NONE`— hasta que termine la animación.

### 3. Implementar animaciones y duraciones
- [x] Usar **30 frames** para enemigos normales, **120 frames** para subenemigos y **480 frames** para jefes.
- [x] Para enemigos sin animación propia, repetir las flamas durante todo el timer. Para los que sí tienen sprites, avanzar de acuerdo con su duración; en jefes, mantener cada sprite 30 frames y dejar el último visible hasta completar los 480.
- [x] Añadir a Iori un estado de muerte que reproduzca los cinco cuadros de `IORIDEF.TIM` y lo desplace hacia atrás con gravedad/colisión para simular la caída.
- [x] Reutilizar `MANYMISC.TIM`, ya cargado en [`gameplay/misc.c`](../../gameplay/misc.c). Crear instancias acotadas de flamas con posiciones aleatorias deterministas dentro del hitbox del enemigo; definir un límite para instancias simultáneas y su comportamiento cuando el límite se alcance.

### 4. Bloquear a Many solo durante muertes de jefe
- [x] En [`ui/gameplay.c`](../../ui/gameplay.c), agregar una rama al bucle principal siguiendo el patrón de las conversaciones: mientras dure una muerte de jefe, no actualizar el movimiento ni aceptar acciones de Many; actualizar su animación idle con [`many_update_idle_animation`](../../gameplay/many.c), renderizar la sala y continuar el bucle.
- [x] Al iniciar el bloqueo, cambiar a Many a estado idle una sola vez, para que no quede congelada otra animación. Mantener el avance y renderizado de la muerte del jefe mientras se bloquea el control.
- [x] Las muertes normales y de subenemigos no bloquean a Many: el juego continúa normalmente.

### 5. Validar
   - Compilar con PSn00bSDK y probar una muerte normal, una de subenemigo y una de jefe.
   - Verificar duración, flamas dentro del hitbox, caída de Iori, bloqueo exclusivo de Many en muertes de jefe y ausencia de interacción de combate durante las animaciones.
   - Confirmar que experiencia, eventos, progreso y eliminación final siguen funcionando.

## Decisión resuelta

Se asignó `ENEMY_FLYING_DEMON` como subenemigo (`ENEMY_CATEGORY_SUBENEMY`, duración 120 frames), mientras que `ENEMY_BAT`, `ENEMY_ZOMBIE`, `ENEMY_SKELETON`, `ENEMY_SKELETON_SOLDIER` y `ENEMY_OZIEL` son normales (`ENEMY_CATEGORY_NORMAL`, duración 30 frames), y `ENEMY_IORI` es jefe (`ENEMY_CATEGORY_BOSS`, duración 480 frames).
