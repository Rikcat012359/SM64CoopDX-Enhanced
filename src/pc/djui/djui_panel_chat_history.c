#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_hud_utils.h"
#include "djui_chat_history.h"
#include "djui_panel_chat_history.h"

#define CHAT_HISTORY_MAX_ITEMS_PER_PAGE 4
#define CHAT_HISTORY_ROW_HEIGHT 42
#define CHAT_HISTORY_ROW_MARGIN 3

static s32 sChatHistoryItemsPerPage = CHAT_HISTORY_MAX_ITEMS_PER_PAGE;

static struct DjuiFlowLayout* sChatHistoryList = NULL;
static struct DjuiInputbox* sChatHistorySearch = NULL;
static struct DjuiButton* sChatHistoryPrev = NULL;
static struct DjuiButton* sChatHistoryNext = NULL;
static struct DjuiText* sChatHistoryPageStatus = NULL;
static s32 sChatHistoryPage = 0;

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

static s32 chat_history_count_matches(const char* query) {
    s32 matches = 0;
    s32 total = djui_chat_history_get_count();
    for (s32 i = 0; i < total; i++) {
        const struct EnhancedChatHistoryEntry* entry = djui_chat_history_get_newest(i);
        if (entry != NULL &&
            (chat_history_contains(entry->playerName, query) ||
             chat_history_contains(entry->message, query))) {
            matches++;
        }
    }
    return matches;
}

static void chat_history_add_message_row(const struct EnhancedChatHistoryEntry* entry) {
    char timeText[24] = "??/?? ??:??";
    struct tm* localTime = localtime(&entry->timestamp);
    if (localTime != NULL) {
        strftime(timeText, sizeof(timeText), "%d/%m %H:%M", localTime);
    }

    char line[ENHANCED_CHAT_HISTORY_LINE_SIZE];
    snprintf(line, sizeof(line), "[%s] %s: %s", timeText, entry->playerName, entry->message);
    struct DjuiText* text = djui_text_create(&sChatHistoryList->base, line);
    djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&text->base, 1.0f, 42);
    struct DjuiColor color = djui_theme_get_current()->interactables.textColor;
    djui_base_set_color(&text->base, color.r, color.g, color.b, color.a);
    djui_base_set_padding(&text->base, 2, 4, 2, 4);
    djui_text_set_alignment(text, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);
}

static void chat_history_rebuild(void) {
    if (sChatHistoryList == NULL) { return; }

    djui_base_destroy_children(&sChatHistoryList->base);

    const char* query = (sChatHistorySearch != NULL) ? sChatHistorySearch->buffer : "";
    s32 matches = chat_history_count_matches(query);
    s32 pageCount = (matches + sChatHistoryItemsPerPage - 1) / sChatHistoryItemsPerPage;
    if (pageCount < 1) { pageCount = 1; }
    if (sChatHistoryPage >= pageCount) { sChatHistoryPage = pageCount - 1; }
    if (sChatHistoryPage < 0) { sChatHistoryPage = 0; }

    s32 firstMatch = sChatHistoryPage * sChatHistoryItemsPerPage;
    s32 matchIndex = 0;
    s32 displayed = 0;
    s32 total = djui_chat_history_get_count();

    for (s32 i = 0; i < total && displayed < sChatHistoryItemsPerPage; i++) {
        const struct EnhancedChatHistoryEntry* entry = djui_chat_history_get_newest(i);
        if (entry == NULL ||
            (!chat_history_contains(entry->playerName, query) &&
             !chat_history_contains(entry->message, query))) {
            continue;
        }

        if (matchIndex++ < firstMatch) { continue; }
        chat_history_add_message_row(entry);
        displayed++;
    }

    if (displayed == 0) {
        struct DjuiText* emptyText = djui_text_create(&sChatHistoryList->base,
                                                       "Nenhuma mensagem encontrada.");
        djui_base_set_size_type(&emptyText->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&emptyText->base, 1.0f, 42);
        struct DjuiColor color = djui_theme_get_current()->interactables.disabledTextColor;
        djui_base_set_color(&emptyText->base, color.r, color.g, color.b, color.a);
        djui_text_set_alignment(emptyText, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    }

    char pageText[64];
    snprintf(pageText, sizeof(pageText), "Página %d/%d — %d mensagens",
             sChatHistoryPage + 1, pageCount, matches);
    djui_text_set_text(sChatHistoryPageStatus, pageText);
    djui_base_set_enabled(&sChatHistoryPrev->base, sChatHistoryPage > 0);
    djui_base_set_enabled(&sChatHistoryNext->base, sChatHistoryPage + 1 < pageCount);
}

static void chat_history_search_changed(UNUSED struct DjuiBase* caller) {
    sChatHistoryPage = 0;
    chat_history_rebuild();
}

static void chat_history_previous(UNUSED struct DjuiBase* caller) {
    if (sChatHistoryPage > 0) {
        sChatHistoryPage--;
        chat_history_rebuild();
    }
}

static void chat_history_next(UNUSED struct DjuiBase* caller) {
    s32 matches = chat_history_count_matches((sChatHistorySearch != NULL) ? sChatHistorySearch->buffer : "");
    s32 pageCount = (matches + sChatHistoryItemsPerPage - 1) / sChatHistoryItemsPerPage;
    if (sChatHistoryPage + 1 < pageCount) {
        sChatHistoryPage++;
        chat_history_rebuild();
    }
}

static void chat_history_back(struct DjuiBase* caller) {
    djui_panel_menu_back(caller);
}

void djui_panel_chat_history_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Histórico do chat", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 3);

    struct DjuiText* searchLabel = djui_text_create(body, "Pesquisar por jogador ou mensagem");
    djui_base_set_size_type(&searchLabel->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&searchLabel->base, 1.0f, 16);
    djui_text_set_alignment(searchLabel, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);

    sChatHistorySearch = djui_inputbox_create(body, 96);
    djui_base_set_size_type(&sChatHistorySearch->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sChatHistorySearch->base, 1.0f, 26);
    djui_interactable_hook_value_change(&sChatHistorySearch->base, chat_history_search_changed);

    sChatHistoryList = djui_flow_layout_create(body);
    djui_base_set_size_type(&sChatHistoryList->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    f32 screenHeight = (f32)djui_hud_get_screen_height();
    f32 panelHeightScale = configDjuiThemeCenter ? DJUI_THEME_CENTERED_HEIGHT : 1.0f;
    f32 availableBodyHeight = screenHeight * panelHeightScale - 32.0f - 64.0f;
    f32 fixedBodyHeight = 3.0f + (6.0f * 3.0f) + 16.0f + 26.0f + 16.0f + 30.0f + 36.0f;
    f32 listHeight = availableBodyHeight - fixedBodyHeight;
    if (listHeight < (CHAT_HISTORY_ROW_HEIGHT + CHAT_HISTORY_ROW_MARGIN)) {
        listHeight = CHAT_HISTORY_ROW_HEIGHT + CHAT_HISTORY_ROW_MARGIN;
    }
    if (listHeight > 190.0f) { listHeight = 190.0f; }
    djui_base_set_size(&sChatHistoryList->base, 1.0f, listHeight);
    sChatHistoryItemsPerPage = (s32)(listHeight / (CHAT_HISTORY_ROW_HEIGHT + CHAT_HISTORY_ROW_MARGIN));
    if (sChatHistoryItemsPerPage < 1) { sChatHistoryItemsPerPage = 1; }
    if (sChatHistoryItemsPerPage > CHAT_HISTORY_MAX_ITEMS_PER_PAGE) { sChatHistoryItemsPerPage = CHAT_HISTORY_MAX_ITEMS_PER_PAGE; }
    djui_base_set_color(&sChatHistoryList->base, 0, 0, 0, 0);
    djui_flow_layout_set_flow_direction(sChatHistoryList, DJUI_FLOW_DIR_DOWN);
    djui_flow_layout_set_margin(sChatHistoryList, 3);

    sChatHistoryPageStatus = djui_text_create(body, "");
    djui_base_set_size_type(&sChatHistoryPageStatus->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sChatHistoryPageStatus->base, 1.0f, 16);
    djui_text_set_alignment(sChatHistoryPageStatus, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);

    struct DjuiFlowLayout* pageControls = djui_flow_layout_create(body);
    djui_base_set_size_type(&pageControls->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&pageControls->base, 1.0f, 30);
    djui_flow_layout_set_flow_direction(pageControls, DJUI_FLOW_DIR_RIGHT);
    djui_flow_layout_set_margin(pageControls, 8);

    sChatHistoryPrev = djui_button_create(&pageControls->base, "Anterior", DJUI_BUTTON_STYLE_NORMAL, chat_history_previous);
    djui_base_set_size(&sChatHistoryPrev->base, 0.48f, 30);
    sChatHistoryNext = djui_button_create(&pageControls->base, "Próxima", DJUI_BUTTON_STYLE_NORMAL, chat_history_next);
    djui_base_set_size(&sChatHistoryNext->base, 0.48f, 30);

    struct DjuiButton* backButton = djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, chat_history_back);
    djui_base_set_size(&backButton->base, 1.0f, 36);

    sChatHistoryPage = 0;
    chat_history_rebuild();
    djui_panel_add(caller, panel, NULL);
}
