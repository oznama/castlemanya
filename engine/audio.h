#pragma once

#include <stdint.h>

/* Codigos de retorno del subsistema de audio. */
typedef enum
{
    AUDIO_OK = 0,
    AUDIO_ERROR_CD_INIT = -1,
    AUDIO_ERROR_READ = -2,
    AUDIO_ERROR_VAG_HEADER = -3,
    AUDIO_ERROR_VAG_SIZE = -4,
    AUDIO_ERROR_SPU_SPACE = -5,
    AUDIO_ERROR_CD = -6
} AudioError;

/* Pista CD-DA de la musica del nivel 1 en la imagen (ver iso.xml).
 * Debe coincidir con el orden de <track> en iso.xml: pista 1 datos, pista 2 audio. */
#define AUDIO_CDDA_LEVEL1_TRACK 2
#define AUDIO_CDDA_LEVEL2_TRACK 3
#define AUDIO_CDDA_LEVEL2_ROOM6_TRACK 4

/* Inicializa la SPU una sola vez y carga en SPU RAM los SFX del latigo,
 * aterrizaje y dano (\\ASSETS\\SOUNDS\\SFX\\LASH.VAG, LAND.VAG, SCREAM.VAG).
 * Debe llamarse antes de reproducir musica CD-DA.
 * Devuelve AUDIO_OK o un codigo de error negativo. */
int audio_init(void);

/* Reproducen una vez su efecto en su voz SPU reservada (canal 0/1/2). */
void audio_play_lash(void);
void audio_play_land(void);
void audio_play_scream(void);

/* Inicia, cambia o detiene la musica de fondo CD-DA segun nivel y habitacion.
 * Cada nivel/habitacion puede mapear a una pista; si no hay pista para esa
 * habitacion se usa la pista del nivel; si el nivel no tiene musica se detiene.
 * No reinicia la pista si ya esta sonando la misma. Devuelve AUDIO_OK o error. */
int audio_set_level_music(uint8_t level, uint8_t room);

/* Comprueba si la musica CD-DA deseada sigue sonando. Si una lectura del CD la
 * interrumpio, la reanuda/reinicia. Llamar periodicamente desde el bucle de
 * gameplay (barato: no emite comandos si la pista sigue activa). */
int audio_ensure_music(void);

/* Detiene la musica CD-DA activa. */
int audio_stop_music(void);
