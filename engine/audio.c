#include <stdint.h>
#include <string.h>

#include <psxcd.h>
#include <psxspu.h>
#include <psxgpu.h>
#include <hwregs_c.h>

#include "audio.h"
#include "cd_loader.h"

/* Flag de progreso de Iori derrotado (LevelProgressId = 3 en level_progress.h).
 * Se define aqui para que engine/ no dependa de helpers/; si el juego no
 * enlaza level_manager, el simbolo debil queda NULL y se trata como "no derrotado". */
#define AUDIO_PROGRESS_IORI_DEFEATED 3u

#ifdef __GNUC__
extern uint8_t level_manager_progress_has(uint16_t progress_id) __attribute__((weak));
#else
extern uint8_t level_manager_progress_has(uint16_t progress_id);
#endif

/*
 * Politica de recursos de audio (PS1 SPU, 512 KiB de SPU RAM):
 *
 * - Los primeros 4 KiB (0x0000..0x0FFF) estan reservados por la consola y
 *   psxspu (buffers de captura + sample dummy de 16 bytes en 0x1000).
 * - Voces SPU 0..12 reservadas para SFX, una por efecto, de modo que dos efectos
 *   distintos nunca se cortan entre si cuando sus eventos coinciden. Ningun
 *   otro sistema debe usar estas voces. Si un mismo efecto se vuelve a
 *   disparar mientras suena, se reinicia en su propia voz.
 * - Muestras cargadas una sola vez en SPU RAM, asignadas secuencialmente desde
 *   la direccion 0x1010 (despues del sample dummy del SDK en 0x1000), con cada
 *   inicio alineado a 64 bytes y cada transferencia redondeada a bloques DMA de
 *   64 bytes (tamanos maximos actuales):
 *     LASH.VAG    :  3008 bytes -> 0x1040..0x1C00
 *     LAND.VAG    :  3840 bytes -> 0x1C00..0x2B00
 *     SCREAM.VAG  :  3968 bytes -> 0x2B00..0x3A80
 *     LVLP.VAG    :  7872 bytes -> 0x3A80..0x5940
 *     MNYPK.VAG   :  3136 bytes -> 0x5940..0x6580
 *     BGDRP.VAG   :  3072 bytes -> 0x6580..0x7180
 *     BURN.VAG    :  5184 bytes -> 0x7180..0x85C0
 *     STBPSH.VAG  : 10368 bytes -> 0x85C0..0xAE40
 *     IORI01.VAG  : 12096 bytes -> 0xAE40..0xDD80
 *     IORI02.VAG  :  3904 bytes -> 0xDD80..0xECC0
 *     IORI03.VAG  :  3328 bytes -> 0xECC0..0xF9C0
 *     IORI04.VAG  :  1408 bytes -> 0xF9C0..0xFF40
 *     IORI05.VAG  : 14400 bytes -> 0xFF40..0x13780
 *   El resto de SPU RAM queda libre. La musica se reproduce como XA-ADPCM
 *   desde el disco (no consume SPU RAM).
 * - Volumen: SFX al 75 % (0x3000 por lado). El volumen de la salida XA usa el
 *   mezclador CD de la SPU a 0x7fff/0x7fff y master a 0x3fff/0x3fff.
 */

/* Voces SPU reservadas para efectos de sonido. */
#define AUDIO_SFX_CHANNEL_LASH 0u
#define AUDIO_SFX_CHANNEL_LAND 1u
#define AUDIO_SFX_CHANNEL_SCREAM 2u
#define AUDIO_SFX_CHANNEL_LIFEUP 3u
#define AUDIO_SFX_CHANNEL_MONEY_PICKUP 4u
#define AUDIO_SFX_CHANNEL_BAG_DROP 5u
#define AUDIO_SFX_CHANNEL_BURN 6u
#define AUDIO_SFX_CHANNEL_PUNCH 7u
#define AUDIO_SFX_CHANNEL_STONE_PUSH 8u
#define AUDIO_SFX_CHANNEL_IORI_INTRO 9u
#define AUDIO_SFX_CHANNEL_IORI_H1 10u
#define AUDIO_SFX_CHANNEL_IORI_H2 11u
#define AUDIO_SFX_CHANNEL_IORI_S1 12u
#define AUDIO_SFX_CHANNEL_IORI_S2 13u
#define AUDIO_SFX_CHANNEL_IORI_HURT 14u
#define AUDIO_SFX_CHANNEL_IORI_WIN 15u
#define AUDIO_SFX_CHANNEL_IORI_DIE 16u
#define AUDIO_SFX_CHANNEL_MASK ((1u << AUDIO_SFX_CHANNEL_LASH) | \
                                (1u << AUDIO_SFX_CHANNEL_LAND) | \
                                (1u << AUDIO_SFX_CHANNEL_SCREAM) | \
                                (1u << AUDIO_SFX_CHANNEL_LIFEUP) | \
                                (1u << AUDIO_SFX_CHANNEL_MONEY_PICKUP) | \
                                (1u << AUDIO_SFX_CHANNEL_BAG_DROP) | \
                                (1u << AUDIO_SFX_CHANNEL_BURN) | \
                                (1u << AUDIO_SFX_CHANNEL_PUNCH) | \
                                (1u << AUDIO_SFX_CHANNEL_STONE_PUSH) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_INTRO) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_H1) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_H2) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_S1) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_S2) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_HURT) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_WIN) | \
                                (1u << AUDIO_SFX_CHANNEL_IORI_DIE))

/* Direccion de inicio en SPU RAM, despues del espacio reservado por el SDK. */
#define AUDIO_SPU_START_ADDR 0x1010u
#define AUDIO_SPU_RAM_SIZE 0x80000u

/* Limite estatico para la copia del VAG en RAM principal (suficiente para un SFX). */
#define AUDIO_VAG_MAX_FILE_SIZE 32768u
/* Tamano maximo de una transferencia ya alineada a bloques de 64 bytes. */
#define AUDIO_VAG_MAX_TRANSFER_SIZE 32768u
/* El DMA de SPU transfiere en bloques de 64 bytes. */
#define AUDIO_SPU_DMA_BLOCK 64u

/* Volumen de SFX por lado (15-bit, 0x3fff = unidad). */
#define AUDIO_SFX_VOLUME 0x3000
/* Volumen XA/CD en el mezclador de la SPU (0x7fff = maximo). */
#define AUDIO_CD_VOLUME 0x7fff
/* Volumen master de la SPU (0x3fff = unidad). */
#define AUDIO_MASTER_VOLUME 0x3fff

/* Encabezado estandar de VAG (48 bytes, campos big-endian). */
#define VAG_HEADER_SIZE 48u
/* Variante de wav2vag con 16 bytes de silencio entre 0x30 y 0x3f: datos en 0x40. */
#define VAG_HEADER_SIZE_ALT 64u
#define VAG_MAGIC 0x70474156u /* "VAGp" en little-endian */
#define VAG_MIN_SAMPLE_RATE 4000u
#define VAG_MAX_SAMPLE_RATE 44100u

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t interleave;
    uint32_t size;        /* big-endian: bytes de payload ADPCM */
    uint32_t sample_rate; /* big-endian: Hz */
    uint16_t reserved[5];
    uint16_t channels;
    char name[16];
} VagHeader;

typedef struct
{
    const char *path;
    uint8_t channel;
    uint8_t gain_steps; /* Pasos de reduccion del shift ADPCM para aumentar nivel. */
    uint8_t loaded;
    uint32_t spu_addr;
    uint32_t sample_rate;
} AudioSfxSlot;

static uint8_t audio_spu_initialized;
static uint32_t audio_spu_next_addr = AUDIO_SPU_START_ADDR;

/* Un slot por efecto; cada uno conserva su direccion SPU y tasa de muestreo. */
static AudioSfxSlot audio_sfx[AUDIO_SFX_COUNT] = {
    {"\\ASSETS\\SOUNDS\\SFX\\LASH.VAG", AUDIO_SFX_CHANNEL_LASH, 0, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\LAND.VAG", AUDIO_SFX_CHANNEL_LAND, 2, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\SCREAM.VAG", AUDIO_SFX_CHANNEL_SCREAM, 0, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\LVLP.VAG", AUDIO_SFX_CHANNEL_LIFEUP, 3, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\MNYPK.VAG", AUDIO_SFX_CHANNEL_MONEY_PICKUP, 4, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\BGDRP.VAG", AUDIO_SFX_CHANNEL_BAG_DROP, 4, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\BURN.VAG", AUDIO_SFX_CHANNEL_BURN, 1, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\PUNCH.VAG", AUDIO_SFX_CHANNEL_PUNCH, 1, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\STBPSH.VAG", AUDIO_SFX_CHANNEL_STONE_PUSH, 0, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORI01.VAG", AUDIO_SFX_CHANNEL_IORI_INTRO, 0, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORIH1.VAG", AUDIO_SFX_CHANNEL_IORI_H1, 4, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORIH2.VAG", AUDIO_SFX_CHANNEL_IORI_H2, 4, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORIS1.VAG", AUDIO_SFX_CHANNEL_IORI_S1, 4, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORIS2.VAG", AUDIO_SFX_CHANNEL_IORI_S2, 4, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORIHRT.VAG", AUDIO_SFX_CHANNEL_IORI_HURT, 0, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORIWN.VAG", AUDIO_SFX_CHANNEL_IORI_WIN, 0, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\IORID.VAG", AUDIO_SFX_CHANNEL_IORI_DIE, 0, 0, 0, 0},
};

/* Buffer estatico alineado a 64 bytes para la copia ADPCM del VAG (reutilizado
 * secuencialmente: cada carga espera a que termine su DMA antes de la siguiente). */
static uint8_t audio_vag_buffer[AUDIO_VAG_MAX_FILE_SIZE]
    __attribute__((aligned(AUDIO_SPU_DMA_BLOCK)));

/* Musica XA deseada segun nivel/habitacion (0-31 o 0xFF = sin musica). */
static uint8_t audio_desired_channel = 0xff;
static uint8_t audio_playing_channel;
static uint8_t audio_playing;
static uint8_t audio_paused;
static volatile uint32_t audio_xa_frame_counter;
static uint32_t audio_xa_start_ms;
static CdlFILE audio_xa_file;
static uint8_t audio_xa_file_found;
static uint8_t audio_xa_vblank_registered;

/* Tablas por canal XA intercalado en MUSIC.XA (ver engine/audio.h):
 *   canal 0 -> pista 1: menu principal (46 s), loop desde el segundo 0
 *   canal 1 -> pista 2: game over (9 s), sin loop: al terminar se detiene
 *   canal 2 -> pista 3: nivel 1 (104 s), loop desde el segundo 43
 *   canal 3 -> pista 4: nivel 2 (166 s), loop desde el inicio
 *   canal 4 -> pista 5: nivel 2, sala 6 (122 s), loop desde el segundo 26
 * Loop ms = 0xFFFFFFFF indica una pista que no se repite: al agotarse se
 * detiene la reproduccion en lugar de reiniciarse. */
#define AUDIO_XA_DURATION_COUNT 5
#define AUDIO_XA_NO_LOOP 0xffffffffu
#define AUDIO_XA_STRIDE 8
static const uint32_t audio_xa_duration_ms[AUDIO_XA_DURATION_COUNT] =
    { 46000u, 9000u, 104000u, 166000u, 122000u };
static const uint32_t audio_xa_loop_ms[AUDIO_XA_DURATION_COUNT] =
    { AUDIO_XA_MENU_LOOP_SECOND * 1000u,
      AUDIO_XA_NO_LOOP,
      AUDIO_XA_LEVEL1_LOOP_SECOND * 1000u,
      AUDIO_XA_LEVEL2_LOOP_SECOND * 1000u,
      AUDIO_XA_LEVEL2_ROOM6_LOOP_SECOND * 1000u };

static void audio_xa_vblank(void)
{
    if (audio_playing && !audio_paused)
        ++audio_xa_frame_counter;
}

static int audio_start_xa_channel(
    uint8_t channel,
    uint32_t start_ms,
    uint8_t reset_frame_counter);
static uint32_t audio_xa_position_ms(void);

/* Devuelve el punto de reinicio del canal o AUDIO_XA_NO_LOOP si no se repite. */
static uint32_t audio_xa_channel_loop_ms(uint8_t channel)
{
    if (channel >= AUDIO_XA_DURATION_COUNT)
        return AUDIO_XA_NO_LOOP;
    return audio_xa_loop_ms[channel];
}

/* Arranca el canal en su punto de loop, o lo detiene si la pista no se repite. */
static int audio_xa_restart_or_stop(uint8_t channel)
{
    uint32_t loop_ms = audio_xa_channel_loop_ms(channel);

    if (loop_ms == AUDIO_XA_NO_LOOP)
        return audio_stop_music();
    return audio_start_xa_channel(channel, loop_ms, 1);
}

static uint32_t vag_read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint32_t vag_read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Valida el encabezado y localiza el desplazamiento del payload ADPCM. */
static int audio_parse_vag(
    const uint8_t *data,
    uint32_t file_size,
    uint32_t *out_payload_offset,
    uint32_t *out_payload_size,
    uint32_t *out_sample_rate)
{
    uint32_t magic;
    uint32_t payload_size;
    uint32_t sample_rate;
    uint32_t payload_offset;

    if (file_size < VAG_HEADER_SIZE)
        return AUDIO_ERROR_VAG_HEADER;

    magic = vag_read_le32(data);
    if (magic != VAG_MAGIC)
        return AUDIO_ERROR_VAG_HEADER;

    payload_size = vag_read_be32(data + 12);
    sample_rate = vag_read_be32(data + 16);

    if (sample_rate < VAG_MIN_SAMPLE_RATE || sample_rate > VAG_MAX_SAMPLE_RATE)
        return AUDIO_ERROR_VAG_HEADER;

    /* El payload debe coincidir con el tamano declarado (con o sin bloque de
     * silencio previo de 16 bytes de la variante de wav2vag). */
    if (file_size - VAG_HEADER_SIZE == payload_size)
        payload_offset = VAG_HEADER_SIZE;
    else if (file_size >= VAG_HEADER_SIZE_ALT &&
             file_size - VAG_HEADER_SIZE_ALT == payload_size)
        payload_offset = VAG_HEADER_SIZE_ALT;
    else
        return AUDIO_ERROR_VAG_SIZE;

    if (payload_size == 0 || (payload_size % 16) != 0 ||
        payload_offset + payload_size > file_size)
        return AUDIO_ERROR_VAG_SIZE;

    *out_payload_offset = payload_offset;
    *out_payload_size = payload_size;
    *out_sample_rate = sample_rate;
    return AUDIO_OK;
}

static int audio_load_sfx(AudioSfxSlot *slot)
{
    uint32_t file_size = 0;
    uint32_t payload_offset = 0;
    uint32_t payload_size = 0;
    uint32_t sample_rate = 0;
    uint32_t transfer_size;
    uint32_t spu_addr;
    int status;

    if (!slot)
        return AUDIO_ERROR_VAG_HEADER;

    if (slot->loaded)
        return AUDIO_OK;

    status = cd_read_binary(slot->path, audio_vag_buffer,
                            AUDIO_VAG_MAX_FILE_SIZE, &file_size);
    if (status != 0)
        return AUDIO_ERROR_READ;

    status = audio_parse_vag(audio_vag_buffer, file_size,
                             &payload_offset, &payload_size, &sample_rate);
    if (status != AUDIO_OK)
        return status;

    /* Redondear hacia arriba a bloques de 64 bytes sin leer mas alla del archivo:
     * se copia el payload a un area ya alineada y con cola a cero. */
    transfer_size = (payload_size + AUDIO_SPU_DMA_BLOCK - 1) &
                    ~(AUDIO_SPU_DMA_BLOCK - 1);
    if (transfer_size > AUDIO_VAG_MAX_TRANSFER_SIZE)
        return AUDIO_ERROR_VAG_SIZE;

    /* Inicio de cada sample alineado a 64 bytes (satisface la alineacion de 8
     * bytes exigida por la SPU y la de DMA). */
    spu_addr = (audio_spu_next_addr + AUDIO_SPU_DMA_BLOCK - 1) &
               ~(AUDIO_SPU_DMA_BLOCK - 1);
    if (spu_addr + transfer_size > AUDIO_SPU_RAM_SIZE)
        return AUDIO_ERROR_SPU_SPACE;

    if (payload_offset != 0)
    {
        memmove(audio_vag_buffer, audio_vag_buffer + payload_offset, payload_size);
    }
    if (slot->gain_steps != 0)
    {
        uint32_t offset;

        for (offset = 0; offset < payload_size; offset += 16)
        {
            uint8_t header = audio_vag_buffer[offset];
            uint8_t shift = header & 0x0f;

            if (shift > slot->gain_steps)
                shift -= slot->gain_steps;
            else
                shift = 0;

            audio_vag_buffer[offset] = (header & 0xf0) | shift;
        }
    }
    if (transfer_size > payload_size)
    {
        memset(audio_vag_buffer + payload_size, 0, transfer_size - payload_size);
    }

    SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
    SpuSetTransferStartAddr(spu_addr);
    SpuWrite((const uint32_t *)audio_vag_buffer, transfer_size);
    SpuIsTransferCompleted(SPU_TRANSFER_WAIT);

    slot->spu_addr = spu_addr;
    slot->sample_rate = sample_rate;
    slot->loaded = 1;
    audio_spu_next_addr = spu_addr + transfer_size;

    return AUDIO_OK;
}

static void audio_play_sfx_slot(const AudioSfxSlot *slot, uint16_t speed_fixed)
{
    uint8_t ch;
    uint32_t target_rate;
    uint16_t spu_pitch;

    if (!slot || !slot->loaded) return;

    ch = slot->channel;

    /* Calcular nueva frecuencia en Hz */
    target_rate = ((uint32_t)slot->sample_rate * speed_fixed) >> 8;

    /* Convertir a valor de registro SPU y limitar al máximo del hardware (0x3FFF) */
    spu_pitch = getSPUSampleRate(target_rate);
    if (spu_pitch > 0x3FFF) {
        spu_pitch = 0x3FFF;
    }

    SpuSetKey(0, 1u << ch);

    SPU_CH_FREQ(ch)  = spu_pitch;
    SPU_CH_ADDR(ch)  = getSPUAddr(slot->spu_addr);
    SPU_CH_VOL_L(ch) = AUDIO_SFX_VOLUME;
    SPU_CH_VOL_R(ch) = AUDIO_SFX_VOLUME;
    SPU_CH_ADSR1(ch) = 0x00ff;
    SPU_CH_ADSR2(ch) = 0x0000;

    SpuSetKey(1, 1u << ch);
}

int audio_init(void)
{
    int status;
    uint32_t i;

    if (!audio_spu_initialized)
    {
        SpuInit();
        audio_spu_initialized = 1;
    }

    if (!audio_xa_vblank_registered)
    {
        VSyncCallback(&audio_xa_vblank);
        audio_xa_vblank_registered = 1;
    }

    /* Volumen general de la mezcla y de XA/CD. */
    SpuSetCommonMasterVolume(AUDIO_MASTER_VOLUME, AUDIO_MASTER_VOLUME);
    SpuSetCommonCDVolume(AUDIO_CD_VOLUME, AUDIO_CD_VOLUME);

    /* Todas las voces SFX parten detenidas. */
    SpuSetKey(0, AUDIO_SFX_CHANNEL_MASK);

    if (!cd_ensure_init())
        return AUDIO_ERROR_CD_INIT;

    if (!CdSearchFile(&audio_xa_file, "\\ASSETS\\SOUNDS\\MUSIC.XA;1"))
        return AUDIO_ERROR_READ;
    audio_xa_file_found = 1;

    for (i = 0; i < AUDIO_SFX_COUNT; i++)
    {
        status = audio_load_sfx(&audio_sfx[i]);
        if (status != AUDIO_OK)
            return status;
    }

    return AUDIO_OK;
}

void audio_play_sfx(uint8_t sfx_id, uint16_t speed_fixed)
{
    audio_play_sfx_slot(&audio_sfx[sfx_id], speed_fixed);
}

int audio_stop_music(void)
{
    if (audio_playing && !CdControlB(CdlPause, 0, 0))
        return AUDIO_ERROR_CD;

    audio_desired_channel = 0xff;
    audio_xa_start_ms = 0;
    audio_paused = 0;
    audio_playing = 0;
    audio_playing_channel = 0xff;
    audio_xa_frame_counter = 0;
    return AUDIO_OK;
}

int audio_pause_music(void)
{
    uint32_t position_ms;

    if (audio_desired_channel == 0xff || !audio_playing || audio_paused)
        return AUDIO_OK;

    position_ms = audio_xa_position_ms();
    if (!CdControlB(CdlPause, 0, 0))
        return AUDIO_ERROR_CD;

    audio_xa_start_ms = position_ms;
    audio_xa_frame_counter = 0;
    audio_playing = 0;
    audio_paused = 1;
    return AUDIO_OK;
}

int audio_resume_music(void)
{
    int status;
    uint32_t duration_ms;

    if (!audio_paused)
        return AUDIO_OK;

    if (audio_desired_channel == 0xff)
    {
        audio_paused = 0;
        return AUDIO_OK;
    }

    if (audio_playing_channel < AUDIO_XA_DURATION_COUNT)
    {
        duration_ms = audio_xa_duration_ms[audio_playing_channel];
        if (audio_xa_start_ms >= duration_ms)
        {
            uint32_t loop_ms = audio_xa_channel_loop_ms(audio_playing_channel);

            if (loop_ms == AUDIO_XA_NO_LOOP)
            {
                audio_paused = 0;
                return audio_stop_music();
            }
            audio_xa_start_ms = loop_ms;
        }
    }

    status = audio_start_xa_channel(
        audio_desired_channel, audio_xa_start_ms, 1);
    if (status != AUDIO_OK)
        return status;

    audio_paused = 0;
    return AUDIO_OK;
}

/* Devuelve 1 si Iori sigue sin ser derrotado segun el progreso persistente. */
static uint8_t audio_iori_not_defeated(void)
{
    if (!level_manager_progress_has)
        return 1;

    return !level_manager_progress_has(AUDIO_PROGRESS_IORI_DEFEATED);
}

/* Traduce (nivel, habitacion) al canal XA intercalado. */
static uint8_t audio_channel_for_room(uint8_t level, uint8_t room)
{
    switch (level)
    {
    case 1:
        return AUDIO_XA_LEVEL1_CHANNEL;
    case 2:
        if (room == 6 && audio_iori_not_defeated())
            return AUDIO_XA_LEVEL2_ROOM6_CHANNEL;
        return AUDIO_XA_LEVEL2_CHANNEL;
    default:
        return 0xff;
    }
}

static uint32_t audio_xa_ms_to_frames(uint32_t ms)
{
    if (GetVideoMode() == MODE_PAL)
        return (ms * 50u) / 1000u;
    return (ms * 5994u) / 100000u;
}

static uint32_t audio_xa_frames_to_ms(uint32_t frames)
{
    if (GetVideoMode() == MODE_PAL)
        return (frames * 1000u) / 50u;
    return (frames * 100000u) / 5994u;
}

static uint32_t audio_xa_position_ms(void)
{
    uint32_t position_ms = audio_xa_start_ms +
        audio_xa_frames_to_ms(audio_xa_frame_counter);

    if (audio_playing_channel < AUDIO_XA_DURATION_COUNT &&
        position_ms > audio_xa_duration_ms[audio_playing_channel])
    {
        position_ms = audio_xa_duration_ms[audio_playing_channel];
    }

    return position_ms;
}

static uint32_t audio_xa_remaining_frames(uint8_t channel)
{
    uint32_t duration_ms;

    if (channel >= AUDIO_XA_DURATION_COUNT)
        return 0;

    duration_ms = audio_xa_duration_ms[channel];
    if (audio_xa_start_ms >= duration_ms)
        return 0;

    return audio_xa_ms_to_frames(duration_ms - audio_xa_start_ms);
}

static int audio_start_xa_channel(
    uint8_t channel,
    uint32_t start_ms,
    uint8_t reset_frame_counter)
{
    uint8_t mode;
    CdlFILTER filter;
    CdlLOC loc;
    int lba;

    if (!audio_xa_file_found || !cd_ensure_init())
        return AUDIO_ERROR_CD_INIT;

    mode = CdlModeSpeed | CdlModeRT | CdlModeSF;
    if (!CdControlB(CdlSetmode, &mode, 0))
        return AUDIO_ERROR_CD;

    filter.file = 1;
    filter.chan = channel;
    filter.pad = 0;

    CdlATV vol;
    // Rango de 0 a 127 (0x40 = 64 ≈ 50% de volumen)
    vol.val0 = 0x40; // Canal Izquierdo del CD -> Altavoz Izquierdo (L-to-L)
    vol.val1 = 0x00; // Canal Izquierdo del CD -> Altavoz Derecho (L-to-R)
    vol.val2 = 0x40; // Canal Derecho del CD   -> Altavoz Derecho (R-to-R)
    vol.val3 = 0x00; // Canal Derecho del CD   -> Altavoz Izquierdo (R-to-L)
    CdMix(&vol);

    if (!CdControlB(CdlSetfilter, &filter, 0))
        return AUDIO_ERROR_CD;

    if (start_ms == 0)
    {
        if (!CdControlB(CdlReadS, &audio_xa_file.pos, 0))
            return AUDIO_ERROR_CD;
    }
    else
    {
        uint32_t cycle = (start_ms * 75u) / 4000u;
        lba = CdPosToInt(&audio_xa_file.pos) + (int)(cycle * AUDIO_XA_STRIDE);
        CdIntToPos(lba, &loc);
        if (!CdControlB(CdlReadS, &loc, 0))
            return AUDIO_ERROR_CD;
    }

    audio_playing_channel = channel;
    audio_playing = 1;
    audio_xa_start_ms = start_ms;
    if (reset_frame_counter)
        audio_xa_frame_counter = 0;
    return AUDIO_OK;
}

int audio_play_menu_music(void)
{
    int status;

    audio_desired_channel = AUDIO_XA_MENU_CHANNEL;
    audio_paused = 0;

    /* Ya suena la pista del menu (p. ej. tras volver de gameplay): no reiniciar. */
    if (audio_playing && audio_playing_channel == AUDIO_XA_MENU_CHANNEL)
        return AUDIO_OK;

    audio_xa_start_ms = 0;

    if (audio_playing && !CdControlB(CdlPause, 0, 0))
        return AUDIO_ERROR_CD;
    audio_playing = 0;

    status = audio_start_xa_channel(AUDIO_XA_MENU_CHANNEL, 0, 1);
    return status;
}

int audio_play_game_over_music(void)
{
    audio_desired_channel = AUDIO_XA_GAME_OVER_CHANNEL;
    audio_paused = 0;
    audio_xa_start_ms = 0;

    if (audio_playing && !CdControlB(CdlPause, 0, 0))
        return AUDIO_ERROR_CD;
    audio_playing = 0;

    return audio_start_xa_channel(AUDIO_XA_GAME_OVER_CHANNEL, 0, 1);
}

int audio_set_level_music(uint8_t level, uint8_t room)
{
    uint8_t channel = audio_channel_for_room(level, room);
    audio_desired_channel = channel;

    if (channel == 0xff)
        return audio_stop_music();

    if (audio_paused)
    {
        if (audio_playing_channel != channel)
        {
            audio_playing_channel = channel;
            audio_xa_start_ms = 0;
            audio_xa_frame_counter = 0;
        }
        return AUDIO_OK;
    }

    if (audio_playing && audio_playing_channel == channel)
        return AUDIO_OK;

    audio_xa_start_ms = 0;

    if (audio_playing && !CdControlB(CdlPause, 0, 0))
        return AUDIO_ERROR_CD;
    audio_playing = 0;

    return audio_start_xa_channel(channel, 0, 1);
}

int audio_ensure_music(void)
{
    uint8_t status;
    uint32_t threshold_frames;
    uint32_t position_ms;

    if (audio_desired_channel == 0xff)
        return AUDIO_OK;

    if (audio_paused)
        return AUDIO_OK;

    if (!audio_playing)
        return audio_start_xa_channel(
            audio_desired_channel, audio_xa_start_ms, 1);

    status = CdStatus();

    threshold_frames = audio_xa_remaining_frames(audio_playing_channel);

    if (threshold_frames != 0 &&
        audio_xa_frame_counter >= threshold_frames)
    {
        return audio_xa_restart_or_stop(audio_desired_channel);
    }

    /* Una lectura del CD pudo interrumpir el XA. Reanudar en la posicion
     * estimada por VBlank en vez de volver al inicio del segmento. */
    if (!(status & (CdlStatRead | CdlStatSeek | CdlStatPlay)))
    {
        position_ms = audio_xa_position_ms();
        if (audio_playing_channel < AUDIO_XA_DURATION_COUNT &&
            position_ms >= audio_xa_duration_ms[audio_playing_channel])
        {
            return audio_xa_restart_or_stop(audio_desired_channel);
        }

        return audio_start_xa_channel(
            audio_desired_channel, position_ms, 1);
    }

    return AUDIO_OK;
}
