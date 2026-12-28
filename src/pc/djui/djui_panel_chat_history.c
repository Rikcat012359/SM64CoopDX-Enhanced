#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_chat_history.h"
#include "djui_panel_chat_history.h"

static struct DjuiPaginated* sChatHistoryPaginated = NULL;
static struct DjuiInputbox* sChatHistorySearch = NULL;

static bool chat_history_contains(const char* text, const char* query) {
    if (query == NULL || query[0] == '\0') { return true; }
    if (text == NULL) { return false; }

    size_t queryLength = strlen(query);
    for (const char* start = text; *start != '\0'; start++) {
        size_t i = 0;
        while (i < queryLength && start[i] != '\0' &&
               tolower((unsigned char)start[i]) == tolower((unsigned char)query[i])) {
            i++;
        }
        if (i == queryLength) { return true; }
    }
    return false;
}

static void chat_history_add_empty_message(void) {
    struct DjuiText* emptyText = djui_text_create(&sChatHistoryPaginated->layout->base,
                                                  "Nenhuma mensagem encontrada.");
    djui_base_set_size_type(&emptyText->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&emptyText->base, 1.0f, 44);
    djui_base_set_color(&emptyText->base, 190, 190, 190, 255);
    djui_text_set_alignment(emptyText, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
}

static void chat_history_rebuild(void) {
    if (sChatHistoryPaginated == NULL) { return; }

    djui_base_destroy_children(&sChatHistoryPaginated->layout->base);

    const char* query = (sChatHistorySearch != NULL) ? sChatHistorySearch->buffer : "";
    s32 total = djui_chat_history_get_count();
    s32 visibleCount = 0;

    for (s32 i = 0; i < total; i++) {
        const struct EnhancedChatHistoryEntry* entry = djui_chat_history_get_newest(i);
        if (entry == NULL) { continue; }
        if (!chat_history_contains(entry->playerName, query) &&
            !chat_history_contains(entry->message, query)) {
            continue;
        }

        char timeText[24] = "??/?? ??:??";
        struct tm* localTime = localtime(&entry->timestamp);
        if (localTime != NULL) {
            strftime(timeText, sizeof(timeText), "%d/%m %H:%M", localTime);
        }

        char line[ENHANCED_CHAT_HISTORY_LINE_SIZE];
        snprintf(line, sizeof(line), "[%s] %s: %s", timeText, entry->playerName, entry->message);
        struct DjuiText* text = djui_text_create(&sChatHistoryPaginated->layout->base, line);
        djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&text->base, 1.0f, 44);
        djui_base_set_color(&text->base, 235, 235, 235, 255);
        djui_base_set_padding(&text->base, 2, 4, 2, 4);
        djui_text_set_alignment(text, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);
        visibleCount++;
    }

    if (visibleCount == 0) {
        chat_history_add_empty_message();
    }

    sChatHistoryPaginated->startIndex = 0;
    djui_flow_layout_set_margin(sChatHistoryPaginated->layout, 8);
    djui_paginated_calculate_height(sChatHistoryPaginated);
    // Keep the panel's layout footprint stable as the search results change.
    djui_base_set_size(&sChatHistoryPaginated->base, 1.0f, 300);
}

static void chat_history_search_changed(UNUSED struct DjuiBase* caller) {
    chat_history_rebuild();
}

static void chat_history_back(struct DjuiBase* caller) {
    djui_panel_menu_back(caller);
}

void djui_panel_chat_history_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Histórico do chat", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);

    struct DjuiText* searchLabel = djui_text_create(body, "Pesquisar por jogador ou mensagem");
    djui_base_set_size_type(&searchLabel->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&searchLabel->base, 1.0f, 24);
    djui_base_set_color(&searchLabel->base, 210, 210, 210, 255);
    djui_text_set_alignment(searchLabel, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);

    sChatHistorySearch = djui_inputbox_create(body, 96);
    djui_base_set_size_type(&sChatHistorySearch->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sChatHistorySearch->base, 1.0f, 32);
    djui_interactable_hook_value_change(&sChatHistorySearch->base, chat_history_search_changed);

    sChatHistoryPaginated = djui_paginated_create(body, 5);
    djui_base_set_size_type(&sChatHistoryPaginated->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sChatHistoryPaginated->base, 1.0f, 300);
    djui_flow_layout_set_margin(sChatHistoryPaginated->layout, 8);

    chat_history_rebuild();

    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, chat_history_back);
    djui_panel_add(caller, panel, NULL);
}
