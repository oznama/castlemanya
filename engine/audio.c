#include <stdint.h>
#include <string.h>

#include <psxcd.h>
#include <psxspu.h>
#include <hwregs_c.h>

#include "audio.h"
#include "cd_loader.h"

/*
 * Politica de recursos de audio (PS1 SPU, 512 KiB de SPU RAM):
 *
 * - Los primeros 4 KiB (0x0000..0x0FFF) estan reservados por la consola y
 *   psxspu (buffers de captura + sample dummy de 16 bytes en 0x1000).
 * - Canal SPU reservado para SFX: canal 0. Ningun otro sistema debe usarlo.
 * - Sample del latigo (LASH.VAG) cargado una sola vez en SPU RAM:
 *     direccion 0x1010, tamano de transferencia 3008 bytes (47 bloques de 64),
 *     ocupando 0x1010..0x1BD0. La region queda reservada en exclusiva.
 * - El resto de SPU RAM queda libre. La musica se reproduce como CD-DA desde el
 *   disco (no consume SPU RAM).
 * - Volumen: SFX al 75 % (0x3000 por lado), CD-DA con SpuSetCommonCDVolume a
 *   0x7fff/0x7fff (nivel maximo) y master a 0x3fff/0x3fff (unidad).
 */

/* Canal SPU reservado para efectos de sonido. */
#define AUDIO_SFX_CHANNEL 0u
#define AUDIO_SFX_CHANNEL_MASK (1u << AUDIO_SFX_CHANNEL)

/* Direccion de inicio en SPU RAM, despues del espacio reservado por el SDK. */
#define AUDIO_SPU_START_ADDR 0x1010u
#define AUDIO_SPU_RAM_SIZE 0x80000u

/* Limite estatico para la copia del VAG en RAM principal (suficiente para LASH.VAG). */
#define AUDIO_VAG_MAX_FILE_SIZE 32768u
/* Tamano maximo de una transferencia ya alineada a bloques de 64 bytes. */
#define AUDIO_VAG_MAX_TRANSFER_SIZE 32768u
/* El DMA de SPU transfiere en bloques de 64 bytes. */
#define AUDIO_SPU_DMA_BLOCK 64u

/* Ruta del SFX en la imagen (ver iso.xml). */
#define AUDIO_LASH_PATH "\\ASSETS\\SOUNDS\\SFX\\LASH.VAG"

/* Volumen de SFX por lado (15-bit, 0x3fff = unidad). */
#define AUDIO_SFX_VOLUME 0x3000
/* Volumen CD-DA en el mezclador de la SPU (0x7fff = maximo). */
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

static uint8_t audio_spu_initialized;
static uint8_t audio_sfx_loaded;
static uint32_t audio_sfx_spu_addr;
static uint32_t audio_sfx_sample_rate;

/* Buffer estatico alineado a 64 bytes para la copia ADPCM del VAG. */
static uint8_t audio_vag_buffer[AUDIO_VAG_MAX_FILE_SIZE]
    __attribute__((aligned(AUDIO_SPU_DMA_BLOCK)));

/* Estado de la pista CD-DA actual; 0 = detenida. */
static uint8_t audio_current_track;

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

    if (payload_size == 0 || payload_offset + payload_size > file_size)
        return AUDIO_ERROR_VAG_SIZE;

    *out_payload_offset = payload_offset;
    *out_payload_size = payload_size;
    *out_sample_rate = sample_rate;
    return AUDIO_OK;
}

static int audio_load_lash(void)
{
    uint32_t file_size = 0;
    uint32_t payload_offset = 0;
    uint32_t payload_size = 0;
    uint32_t sample_rate = 0;
    uint32_t transfer_size;
    uint32_t spu_addr = AUDIO_SPU_START_ADDR;
    int status;

    if (audio_sfx_loaded)
        return AUDIO_OK;

    status = cd_read_binary(AUDIO_LASH_PATH, audio_vag_buffer,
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

    if (spu_addr + transfer_size > AUDIO_SPU_RAM_SIZE)
        return AUDIO_ERROR_SPU_SPACE;

    if (payload_offset != 0)
    {
        memmove(audio_vag_buffer, audio_vag_buffer + payload_offset, payload_size);
    }
    if (transfer_size > payload_size)
    {
        memset(audio_vag_buffer + payload_size, 0, transfer_size - payload_size);
    }

    SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
    SpuSetTransferStartAddr(spu_addr);
    SpuWrite((const uint32_t *)audio_vag_buffer, transfer_size);
    SpuIsTransferCompleted(SPU_TRANSFER_WAIT);

    audio_sfx_spu_addr = spu_addr;
    audio_sfx_sample_rate = sample_rate;
    audio_sfx_loaded = 1;

    return AUDIO_OK;
}

int audio_init(void)
{
    int status;

    if (!audio_spu_initialized)
    {
        SpuInit();
        audio_spu_initialized = 1;
    }

    /* Volumen general de la mezcla y del CD-DA. */
    SpuSetCommonMasterVolume(AUDIO_MASTER_VOLUME, AUDIO_MASTER_VOLUME);
    SpuSetCommonCDVolume(AUDIO_CD_VOLUME, AUDIO_CD_VOLUME);

    /* El canal SFX parte detenido. */
    SpuSetKey(0, AUDIO_SFX_CHANNEL_MASK);

    if (audio_sfx_loaded)
        return AUDIO_OK;

    if (!cd_ensure_init())
        return AUDIO_ERROR_CD_INIT;

    status = audio_load_lash();
    if (status != AUDIO_OK)
        return status;

    return AUDIO_OK;
}

void audio_play_lash(void)
{
    uint16_t pitch;

    if (!audio_sfx_loaded)
        return;

    /* Detener el canal antes de reiniciar el sample. */
    SpuSetKey(0, AUDIO_SFX_CHANNEL_MASK);

    pitch = getSPUSampleRate(audio_sfx_sample_rate);

    SPU_CH_FREQ(AUDIO_SFX_CHANNEL) = pitch;
    SPU_CH_ADDR(AUDIO_SFX_CHANNEL) = getSPUAddr(audio_sfx_spu_addr);

    SPU_CH_VOL_L(AUDIO_SFX_CHANNEL) = AUDIO_SFX_VOLUME;
    SPU_CH_VOL_R(AUDIO_SFX_CHANNEL) = AUDIO_SFX_VOLUME;

    /* Envolvente deshabilitada (igual que en vagsample del SDK): el sample
     * suena una vez hasta el final. */
    SPU_CH_ADSR1(AUDIO_SFX_CHANNEL) = 0x00ff;
    SPU_CH_ADSR2(AUDIO_SFX_CHANNEL) = 0x0000;

    SpuSetKey(1, AUDIO_SFX_CHANNEL_MASK);
}

int audio_stop_music(void)
{
    if (audio_current_track == 0)
        return AUDIO_OK;

    if (!CdControlB(CdlPause, 0, 0))
    {
        /* No marcar como detenida si el comando fallo. */
        return AUDIO_ERROR_CD;
    }

    audio_current_track = 0;
    return AUDIO_OK;
}

int audio_set_level_music(uint8_t level)
{
    uint8_t track;
    uint8_t mode;
    uint8_t play_track;

    if (level == 1)
        track = AUDIO_CDDA_LEVEL1_TRACK;
    else
        return audio_stop_music();

    if (audio_current_track == track)
        return AUDIO_OK;

    if (!cd_ensure_init())
        return AUDIO_ERROR_CD_INIT;

    /* Detener cualquier pista previa antes de cambiar de musica. */
    if (audio_current_track != 0)
    {
        if (!CdControlB(CdlPause, 0, 0))
            return AUDIO_ERROR_CD;
        audio_current_track = 0;
    }

    mode = CdlModeDA | CdlModeRept;
    if (!CdControl(CdlSetmode, &mode, 0))
        return AUDIO_ERROR_CD;

    play_track = track;
    if (!CdControl(CdlPlay, &play_track, 0))
        return AUDIO_ERROR_CD;

    audio_current_track = track;
    return AUDIO_OK;
}
