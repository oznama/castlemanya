#pragma once

#include <stdint.h>

typedef enum
{
    EVENT_BANNER_NONE = 0,
    EVENT_BANNER_LEVEL_UP,
    EVENT_BANNER_LIFE_UP,
    EVENT_BANNER_RELIC,
    EVENT_BANNER_MESSAGE,
    EVENT_BANNER_CONVERSATION
} EventBannerType;

#define CONVERSATION_MAX_LINES 8
#define CONVERSATION_MAX_LINE_LEN 48
#define CONVERSATION_MAX_SPEAKER_LEN 20

/* Estructura estática para la conversación activa */
typedef struct
{
    uint16_t dialog_id;                                /* ID del diálogo activo */
    uint8_t current_line;                              /* Índice de la línea actual (0..line_count-1) */
    uint8_t line_count;                                /* Cantidad total de líneas */
    uint8_t portrait_id;                               /* ID del retrato del hablante */
    char speaker_name[CONVERSATION_MAX_SPEAKER_LEN];   /* Nombre de quien habla */
    char current_text[CONVERSATION_MAX_LINE_LEN];      /* Texto de la línea actual */
    const char *lines[CONVERSATION_MAX_LINES];         /* Punteros a las líneas estáticas */
} ActiveConversation;

void event_banner_init(void);
void event_banner_trigger(EventBannerType type, const char *title, const char *subtitle, uint16_t duration_frames);

/* API explícita para iniciar una conversación de múltiples líneas con speaker y retrato */
void event_banner_start_conversation(
    uint16_t dialog_id,
    uint8_t portrait_id,
    const char *speaker_name,
    const char *const *lines,
    uint8_t line_count);

/* Retorna el puntero a la conversación activa, o NULL si no hay conversación */
const ActiveConversation *event_banner_get_conversation(void);

uint8_t event_banner_is_active(void);
void event_banner_update(uint16_t pressed_buttons);
void event_banner_render(void);
const char *event_banner_get_relic_name(uint8_t relic_type);
