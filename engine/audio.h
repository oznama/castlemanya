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

/* Inicializa la SPU una sola vez y carga en SPU RAM el SFX del latigo
 * (\\ASSETS\\SFX\\LASH.VAG). Debe llamarse antes de reproducir musica CD-DA.
 * Devuelve AUDIO_OK o un codigo de error negativo. */
int audio_init(void);

/* Reproduce una vez el SFX del latigo en el canal SPU reservado. */
void audio_play_lash(void);

/* Inicia, cambia o detiene la musica de fondo CD-DA segun el nivel.
 * level == 1 reproduce la pista 2 en bucle; cualquier otro nivel detiene la musica.
 * No reinicia la pista si ya esta sonando la misma. Devuelve AUDIO_OK o error. */
int audio_set_level_music(uint8_t level);

/* Detiene la musica CD-DA activa. */
int audio_stop_music(void);
