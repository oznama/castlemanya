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

typedef enum
{
    AUDIO_SFX_LASH = 0,
    AUDIO_SFX_LAND,
    AUDIO_SFX_SCREAM,
    AUDIO_SFX_BACKSLASH,
    AUDIO_SFX_LIFEUP,
    AUDIO_SFX_MONEY_PICKUP,
    AUDIO_SFX_BAG_DROP,
    AUDIO_SFX_BURN,
    AUDIO_SFX_PUNCH,
    AUDIO_SFX_STONE_PUSH,
    AUIDO_SFX_IORI_INTRO,
    AUIDO_SFX_IORI_H1,
    AUIDO_SFX_IORI_H2,
    AUIDO_SFX_IORI_S1,
    AUIDO_SFX_IORI_S2,
    AUIDO_SFX_IORI_HURT,
    AUIDO_SFX_IORI_WIN,
    AUIDO_SFX_IORI_DIE,
    AUDIO_SFX_OZIEL_ATTACK,
    AUDIO_SFX_WING_FLY,
    AUDIO_SFX_FIREBRND,
    AUDIO_SFX_BELL,
    AUDIO_SFX_COUNT,
} AudioSfxId;

/* Canal XA intercalado en \ASSETS\SOUNDS\MUSIC.XA (ver iso.xml).
 * Coincide con el orden de canciones generado por xa-interleaver. */
#define AUDIO_XA_MENU_CHANNEL 0
#define AUDIO_XA_GAME_OVER_CHANNEL 1
#define AUDIO_XA_LEVEL1_CHANNEL 2
#define AUDIO_XA_LEVEL2_CHANNEL 3
#define AUDIO_XA_LEVEL2_ROOM7_CHANNEL 4
#define AUDIO_XA_LEVEL3_CHANNEL 5
#define AUDIO_XA_LEVEL4_CHANNEL 6

#define AUDIO_XA_DEFAULT_VOLUME_PERCENT 50u
#define AUDIO_XA_LEVEL2_ROOM7_VOLUME_PERCENT 80u

/* Segundo opcional desde el que se reinicia cada loop; 0 = desde el inicio. */
#define AUDIO_XA_MENU_LOOP_SECOND 0
#define AUDIO_XA_LEVEL1_LOOP_SECOND 43
#define AUDIO_XA_LEVEL2_LOOP_SECOND 0
#define AUDIO_XA_LEVEL2_ROOM6_LOOP_SECOND 26
#define AUDIO_XA_LEVEL3_LOOP_SECOND 22
#define AUDIO_XA_LEVEL4_LOOP_SECOND 12

/* Multiplicadores en punto fijo (donde 256 equivale a 1.0x) */
// #define SPEED_0_25X  64   /* 256 * 0.25 */
#define SPEED_0_75X     192  /* 256 * 0.75 */
#define SPEED_1X        256  /* 256 * 1.00 */
// #define SPEED_1_5X   384  /* 256 * 1.50 */
// #define SPEED_2X     512  /* 256 * 2.00 */

/* Inicializa la SPU una sola vez y carga en SPU RAM todos los SFX definidos.
 * Debe llamarse antes de reproducir musica XA.
 * Devuelve AUDIO_OK o un codigo de error negativo. */
int audio_init(void);

/* Reproduce una vez el efecto en su voz SPU reservada. */
void audio_play_sfx(uint8_t sfx_id, uint16_t speed_fixed);

/* Inicia la pista de musica del menu principal (pista 1 de MUSIC.XA, en loop
 * desde el segundo 0). Devuelve AUDIO_OK o error. */
int audio_play_menu_music(void);

/* Inicia la pista de game over (pista 2 de MUSIC.XA, sin loop: al terminar
 * se detiene la reproduccion). Devuelve AUDIO_OK o error. */
int audio_play_game_over_music(void);

/* Inicia, cambia o detiene la musica de fondo XA segun nivel y habitacion.
 * Cada nivel/habitacion puede mapear a un canal del archivo intercalado;
 * si el nivel no tiene musica se detiene. No reinicia el canal si ya esta
 * sonando la misma cancion. Devuelve AUDIO_OK o error. */
int audio_set_level_music(uint8_t level, uint8_t room);

/* Pausa/reanuda el XA conservando su posicion aproximada por contador VBlank. */
int audio_pause_music(void);
int audio_resume_music(void);

/* Comprueba si la musica XA deseada sigue sonando. Si una lectura del CD la
 * interrumpio, la reanuda desde la posicion estimada. Respeta las pausas
 * explicitas. Llamar periodicamente desde el bucle de gameplay. */
int audio_ensure_music(void);

/* Detiene la musica XA activa. */
int audio_stop_music(void);

void sfx_init_sotn_reverb(void);

void sfx_menu_cursor(void);

void sfx_menu_confirm(void);

void sfx_menu_cancel(void);

void sfx_pickup_item_start(void);
void sfx_boss_drop_start(void);

/* Actualiza el arpegio de recogida. Debe llamarse una vez por frame. */
void sfx_pickup_item_update(void);
