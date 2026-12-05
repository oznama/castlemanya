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

void event_banner_init(void);
void event_banner_trigger(EventBannerType type, const char *title, const char *subtitle, uint16_t duration_frames);
uint8_t event_banner_is_active(void);
void event_banner_update(uint16_t pressed_buttons);
void event_banner_render(void);
const char *event_banner_get_relic_name(uint8_t relic_type);
