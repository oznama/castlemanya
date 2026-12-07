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

#define CONVERSATION_MAX_LINES 8 // Maximo 8 lineas de conversacion
#define CONVERSATION_MAX_LINE_LEN 48
#define CONVERSATION_MAX_SPEAKER_LEN 20

typedef struct
{
    const char *speaker_name;
    uint8_t portrait_id;
    const char *text; // Maximo 47 caracteres
} ConversationLine;

/* El guion apunta a datos estáticos definidos por el módulo NPC. */
typedef struct
{
    uint16_t dialog_id;
    uint8_t current_line;
    uint8_t line_count;
    uint8_t portrait_id;
    char speaker_name[CONVERSATION_MAX_SPEAKER_LEN];
    char current_text[CONVERSATION_MAX_LINE_LEN];
    const ConversationLine *lines;
} ActiveConversation;

void event_banner_init(void);
void event_banner_trigger(EventBannerType type, const char *title, const char *subtitle, uint16_t duration_frames);
uint8_t event_banner_start_conversation(uint16_t dialog_id, const ConversationLine *lines, uint8_t line_count);

const ActiveConversation *event_banner_get_conversation(void);

uint8_t event_banner_is_active(void);
void event_banner_update(uint16_t pressed_buttons);
void event_banner_render(void);
const char *event_banner_get_relic_name(uint8_t relic_type);

/* Retorna el puntero a la conversación activa, o NULL si no hay conversación */
const ActiveConversation *event_banner_get_conversation(void);

uint8_t event_banner_is_active(void);
void event_banner_update(uint16_t pressed_buttons);
void event_banner_render(void);
const char *event_banner_get_relic_name(uint8_t relic_type);
