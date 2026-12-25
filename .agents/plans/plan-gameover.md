# Plan: mecanismo de Game Over

1. **Propagar `GameState` desde Many**
   - [X] Cambiar `many_update_in_level` para devolver `GameState`.
   - [X] Devolver `GAME_STATE_GAMEOVER` al terminar la secuencia de muerte y `GAME_STATE_GAME` en las demás rutas, incluidas las salidas tempranas.

2. **Propagar el resultado desde Gameplay**
   - [X] Cambiar `gameplay_main` para devolver `GameState`.
   - [X] Capturar el retorno de `many_update_in_level` en la rama del banner/evento y en la actualización normal.
   - [X] Al recibir `GAME_STATE_GAMEOVER`, salir de los bucles de sala y nivel antes de procesar transiciones.

3. **Añadir el fade a negro**
   - [X] Reutilizar `graphic_fade_overlay` y `gameplay_render_room` para oscurecer la pantalla y presentar un último frame completamente negro antes de llamar a `menu_display`.

4. **Controlar los estados en `main`**
   - [X] `GAME_STATE_GAME`: ejecutar o continuar `gameplay_main`.
   - [X] `GAME_STATE_GAMEOVER`: volver al menú principal.
   - [X] `GAME_STATE_CONTINUE`: conservar el progreso y restaurar HP/MP a sus máximos.
   - [X] Partida nueva: reiniciar el progreso y comenzar en el nivel y sala iniciales.

5. **Conservar y reiniciar el progreso correctamente**
   - [X] Propagar el nivel y la sala finales de `gameplay_main` a `main`, ya que actualmente son variables locales pasadas por valor.
   - [X] Al continuar, conservar nivel, experiencia, atributos y reliquias, pero restablecer el estado transitorio del jugador para que no reaparezca muerto.
   - [X] No depender de `many_init` para reiniciar el progreso: actualmente carga recursos, pero no reinicializa el estado del jugador.

## Validación

- [ ] Compilar con PSn00bSDK.
- [ ] Verificar que la secuencia de muerte devuelve `GAME_STATE_GAMEOVER`.
- [ ] Comprobar que la pantalla llega a negro antes de mostrar el menú.
- [ ] Confirmar que `CONTINUE` conserva el progreso y recupera HP/MP.
- [ ] Confirmar que una partida nueva reinicia progreso y ubicación.