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
 * - Voces SPU reservadas para SFX (una voz por efecto, de modo que dos efectos
 *   distintos nunca se cortan entre si cuando sus eventos coinciden):
 *     canal 0 -> LASH.VAG   (latigo)
 *     canal 1 -> LAND.VAG   (aterrizaje)
 *     canal 2 -> SCREAM.VAG (dano recibido)
 *   Ningun otro sistema debe usar estos canales. Si un mismo efecto se vuelve a
 *   disparar mientras suena, se reinicia en su propia voz (comportamiento
 *   esperado para ataques/golpes consecutivos).
 * - Muestras cargadas una sola vez en SPU RAM, asignadas secuencialmente desde
 *   la direccion 0x1010 (despues del sample dummy del SDK en 0x1000), con cada
 *   inicio alineado a 64 bytes y cada transferencia redondeada a bloques DMA de
 *   64 bytes (tamanos maximos actuales):
 *     LASH.VAG   : 3008 bytes -> 0x1040..0x1C00
 *     LAND.VAG   : 3840 bytes -> 0x1C00..0x2B00
 *     SCREAM.VAG : 3968 bytes -> 0x2B00..0x3A80
 *   El resto de SPU RAM queda libre. La musica se reproduce como CD-DA desde el
 *   disco (no consume SPU RAM).
 * - Volumen: SFX al 75 % (0x3000 por lado), CD-DA con SpuSetCommonCDVolume a
 *   0x7fff/0x7fff (nivel maximo) y master a 0x3fff/0x3fff (unidad).
 */

/* Voces SPU reservadas para efectos de sonido. */
#define AUDIO_SFX_CHANNEL_LASH 0u
#define AUDIO_SFX_CHANNEL_LAND 1u
#define AUDIO_SFX_CHANNEL_SCREAM 2u
#define AUDIO_SFX_CHANNEL_MASK ((1u << AUDIO_SFX_CHANNEL_LASH) | \
                                (1u << AUDIO_SFX_CHANNEL_LAND) | \
                                (1u << AUDIO_SFX_CHANNEL_SCREAM))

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

typedef enum
{
    AUDIO_SFX_LASH = 0,
    AUDIO_SFX_LAND,
    AUDIO_SFX_SCREAM,
    AUDIO_SFX_COUNT
} AudioSfxId;

typedef struct
{
    const char *path;
    uint8_t channel;
    uint8_t loaded;
    uint32_t spu_addr;
    uint32_t sample_rate;
} AudioSfxSlot;

static uint8_t audio_spu_initialized;
static uint32_t audio_spu_next_addr = AUDIO_SPU_START_ADDR;

/* Un slot por efecto; cada uno conserva su direccion SPU y tasa de muestreo. */
static AudioSfxSlot audio_sfx[AUDIO_SFX_COUNT] = {
    {"\\ASSETS\\SOUNDS\\SFX\\LASH.VAG", AUDIO_SFX_CHANNEL_LASH, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\LAND.VAG", AUDIO_SFX_CHANNEL_LAND, 0, 0, 0},
    {"\\ASSETS\\SOUNDS\\SFX\\SCREAM.VAG", AUDIO_SFX_CHANNEL_SCREAM, 0, 0, 0},
};

/* Buffer estatico alineado a 64 bytes para la copia ADPCM del VAG (reutilizado
 * secuencialmente: cada carga espera a que termine su DMA antes de la siguiente). */
static uint8_t audio_vag_buffer[AUDIO_VAG_MAX_FILE_SIZE]
    __attribute__((aligned(AUDIO_SPU_DMA_BLOCK)));

/* Pista CD-DA deseada segun nivel/habitacion (0 = sin musica).
 * Es la fuente de verdad para reanudar la musica tras lecturas del CD. */
static uint8_t audio_desired_track;
/* Pista CD-DA que el controlador esta reproduciendo ahora mismo (0 = detenida). */
static uint8_t audio_playing_track;
/* Ultima posicion fisica conocida de la pista en reproduccion (via CdlGetlocP),
 * para reanudar la musica tras una lectura del CD sin volver al inicio. */
static CdlLOCINFOP audio_last_locp;
static uint8_t audio_last_locp_valid;
static uint16_t audio_locp_poll_counter;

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

static void audio_play_sfx_slot(const AudioSfxSlot *slot)
{
    uint8_t ch;

    if (!slot || !slot->loaded)
        return;

    ch = slot->channel;

    /* Detener la voz antes de reiniciar el sample. */
    SpuSetKey(0, 1u << ch);

    SPU_CH_FREQ(ch) = getSPUSampleRate(slot->sample_rate);
    SPU_CH_ADDR(ch) = getSPUAddr(slot->spu_addr);

    SPU_CH_VOL_L(ch) = AUDIO_SFX_VOLUME;
    SPU_CH_VOL_R(ch) = AUDIO_SFX_VOLUME;

    /* Envolvente deshabilitada (igual que en vagsample del SDK): el sample
     * suena una vez hasta el final. */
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

    /* Volumen general de la mezcla y del CD-DA. */
    SpuSetCommonMasterVolume(AUDIO_MASTER_VOLUME, AUDIO_MASTER_VOLUME);
    SpuSetCommonCDVolume(AUDIO_CD_VOLUME, AUDIO_CD_VOLUME);

    /* Todas las voces SFX parten detenidas. */
    SpuSetKey(0, AUDIO_SFX_CHANNEL_MASK);

    if (!cd_ensure_init())
        return AUDIO_ERROR_CD_INIT;

    for (i = 0; i < AUDIO_SFX_COUNT; i++)
    {
        status = audio_load_sfx(&audio_sfx[i]);
        if (status != AUDIO_OK)
            return status;
    }

    return AUDIO_OK;
}

void audio_play_lash(void)
{
    audio_play_sfx_slot(&audio_sfx[AUDIO_SFX_LASH]);
}

void audio_play_land(void)
{
    audio_play_sfx_slot(&audio_sfx[AUDIO_SFX_LAND]);
}

void audio_play_scream(void)
{
    audio_play_sfx_slot(&audio_sfx[AUDIO_SFX_SCREAM]);
}

int audio_stop_music(void)
{
    audio_desired_track = 0;

    if (audio_playing_track == 0)
        return AUDIO_OK;

    /* Solo pausar si el controlador esta reproduciendo CD-DA; si una lectura ya
     * lo detuvo, no emitir comandos innecesarios. */
    if ((CdStatus() & CdlStatPlay) && !CdControlB(CdlPause, 0, 0))
    {
        /* No marcar como detenida si el comando fallo. */
        return AUDIO_ERROR_CD;
    }

    audio_playing_track = 0;
    return AUDIO_OK;
}

/* Traduce (nivel, habitacion) a su pista CD-DA; 0 = sin musica. */
static uint8_t audio_track_for_room(uint8_t level, uint8_t room)
{
    switch (level)
    {
    case 1:
        return AUDIO_CDDA_LEVEL1_TRACK;
    case 2:
        return room == 6 ? AUDIO_CDDA_LEVEL2_ROOM6_TRACK : AUDIO_CDDA_LEVEL2_TRACK;
    default:
        return 0;
    }
}

/* Inicia fisicamente una pista CD-DA (deteniendo la actual si corresponde).
 * resume_at_position: si es distinto de 0 y hay una posicion valida guardada
 * para esta misma pista, reanuda desde esa posicion en vez del inicio. */
static int audio_start_track(uint8_t track, uint8_t resume_at_position)
{
    uint8_t mode;
    uint8_t play_track;
    uint8_t resume = 0;
    CdlLOC loc;

    if (!cd_ensure_init())
        return AUDIO_ERROR_CD_INIT;

    /* Detener cualquier pista previa que siga sonando antes de cambiar de musica. */
    if (audio_playing_track != 0 && (CdStatus() & CdlStatPlay))
    {
        if (!CdControlB(CdlPause, 0, 0))
            return AUDIO_ERROR_CD;
    }
    audio_playing_track = 0;

    mode = CdlModeDA | CdlModeRept;
    if (!CdControl(CdlSetmode, &mode, 0))
        return AUDIO_ERROR_CD;

    if (resume_at_position && audio_last_locp_valid)
        resume = 1;

    if (resume)
    {
        /* Reanudar en la ultima posicion fisica conocida (MSF absoluto). */
        loc.minute = audio_last_locp.minute;
        loc.second = audio_last_locp.second;
        loc.sector = audio_last_locp.sector;
        loc.track = track;

        if (!CdControl(CdlSetloc, &loc, 0))
            return AUDIO_ERROR_CD;
        /* CdlPlay con pista 0 continua desde la posicion fijada por Setloc. */
        play_track = 0;
        if (!CdControl(CdlPlay, &play_track, 0))
            return AUDIO_ERROR_CD;
    }
    else
    {
        play_track = track;
        if (!CdControl(CdlPlay, &play_track, 0))
            return AUDIO_ERROR_CD;
    }

    audio_last_locp_valid = 0;
    audio_locp_poll_counter = 0;
    audio_playing_track = track;
    return AUDIO_OK;
}

int audio_set_level_music(uint8_t level, uint8_t room)
{
    uint8_t track = audio_track_for_room(level, room);

    /* Actualizar la pista deseada aunque este nivel no tenga musica (0). */
    audio_desired_track = track;

    if (track == 0)
        return audio_stop_music();

    /* Si el controlador sigue reproduciendo la pista correcta, no reiniciar. */
    if (audio_playing_track == track && (CdStatus() & CdlStatPlay))
        return AUDIO_OK;

    /* Si se pide la misma pista que estaba sonando, reanudar en su posicion. */
    return audio_start_track(track, audio_playing_track == track);
}

int audio_ensure_music(void)
{
    /* Reanudar la pista deseada si alguna lectura de CD detuvo la reproduccion.
     * No reinicia si la pista correcta ya esta sonando ni si no hay musica deseada. */
    uint8_t status;

    if (audio_desired_track == 0)
        return AUDIO_OK;

    status = CdStatus();

    /* Si el controlador sigue reproduciendo CD-DA (estado Play) y no esta
     * ocupado leyendo/buscando, la musica deseada continua activa. Aprovechar
     * para refrescar periodicamente la posicion fisica de la pista. */
    if ((status & CdlStatPlay) && !(status & (CdlStatSeek | CdlStatRead)))
    {
        audio_playing_track = audio_desired_track;

        if (++audio_locp_poll_counter >= 15)
        {
            audio_locp_poll_counter = 0;
            if (CdControl(CdlGetlocP, 0, (uint8_t *)&audio_last_locp))
                audio_last_locp_valid = 1;
        }

        return AUDIO_OK;
    }

    /* Las lecturas del CD (texturas, fondos, enemigos) dejan el controlador en
     * estado Read/Seek o idle y detienen el CD-DA: reanudar la pista deseada. */
    if (audio_playing_track == audio_desired_track &&
        (status & (CdlStatSeek | CdlStatRead)))
    {
        /* El controlador esta ocupado; intentar de nuevo en el proximo frame. */
        return AUDIO_OK;
    }

    return audio_start_track(audio_desired_track, audio_playing_track == audio_desired_track);
}
