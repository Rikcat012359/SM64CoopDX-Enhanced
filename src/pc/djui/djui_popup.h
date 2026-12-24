#pragma once
#include "djui.h"

struct DjuiPopup {
    struct DjuiBase base;
    struct DjuiText* text;
};

/* |description|Creates a popup that says `message` and has `lines`|descriptionEnd| */
void djui_popup_create(const char* message, int lines);
void djui_popup_update(void);

/* Independent bottom notification cards used by the CoopResenha integration. */
void djui_notification_create(const char* title, const char* sender, const char* preview, const char* context);
void djui_notification_update(void);
void djui_notification_shutdown(void);
