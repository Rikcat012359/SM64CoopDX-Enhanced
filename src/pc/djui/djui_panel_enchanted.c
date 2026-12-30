#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_enchanted.h"
#include "djui_panel_fmods.h"
#include "djui_panel_tab_settings.h"
#include "djui_panel_coopresenha.h"
#include "djui_theme.h"
#include "djui_searchbox.h"
#include "djui_chat_message.h"
#include "pc/configfile.h"
#include "pc/lua/smlua_hooks.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static void djui_panel_personalization_save(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
}

static void djui_panel_personalization_theme_change(UNUSED struct DjuiBase* caller) {
    if (configDjuiTheme >= DJUI_THEME_MAX) { configDjuiTheme = DJUI_THEME_DARK; }
    djui_theme_set_override((enum DjuiThemeType)configDjuiTheme);
    configfile_save(configfile_name());
    smlua_call_event_hooks(HOOK_ON_DJUI_THEME_CHANGED);
}

static struct DjuiSearchbox* sEnhancedHistorySearch = NULL;
static struct DjuiText* sEnhancedHistoryInfo = NULL;
static struct DjuiText* sEnhancedHistoryResults = NULL;

static bool djui_panel_chat_history_contains(const char* text, const char* query) {
    if (query == NULL || query[0] == '\0') { return true; }
    if (text == NULL) { return false; }

    size_t queryLength = strlen(query);
    for (const char* start = text; *start; start++) {
        size_t i = 0;
        while (i < queryLength && start[i] != '\0' &&
               tolower((unsigned char)start[i]) == tolower((unsigned char)query[i])) {
            i++;
        }
        if (i == queryLength) { return true; }
    }
    return false;
}

static void djui_panel_chat_history_update(void) {
    if (sEnhancedHistorySearch == NULL || sEnhancedHistoryInfo == NULL || sEnhancedHistoryResults == NULL) { return; }

    const char* query = sEnhancedHistorySearch->inputbox->buffer;
    u32 count = djui_chat_history_count();
    u32 matches = 0;
    u32 shown = 0;
    char output[4096] = { 0 };
    size_t used = 0;

    for (s32 i = (s32)count - 1; i >= 0; i--) {
        const char* message = djui_chat_history_get_message((u32)i);
        if (!djui_panel_chat_history_contains(message, query)) { continue; }
        matches++;

        if (shown < 5 && used < sizeof(output) - 1) {
            int written = snprintf(output + used, sizeof(output) - used, "- %.32s\n", message);
            if (written > 0) {
                size_t remaining = sizeof(output) - used;
                used += ((size_t)written >= remaining) ? remaining - 1 : (size_t)written;
                shown++;
            }
        }
    }

    if (count == 0) {
        snprintf(output, sizeof(output), "O histórico ainda está vazio.");
    } else if (matches == 0) {
        snprintf(output, sizeof(output), "Nenhuma mensagem corresponde à pesquisa.");
    }

    char info[128];
    snprintf(info, sizeof(info), "%u resultado(s) de %u mensagens. Exibindo até 5 recentes.", matches, count);
    djui_text_set_text(sEnhancedHistoryInfo, info);
    djui_text_set_text(sEnhancedHistoryResults, output);
}

static void djui_panel_chat_history_search_changed(UNUSED struct DjuiBase* caller) {
    djui_panel_chat_history_update();
}

static void djui_panel_chat_history_clear(UNUSED struct DjuiBase* caller) {
    djui_chat_history_clear();
    djui_panel_chat_history_update();
}

static void djui_panel_chat_history_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Histórico do Chat", false);
    djui_base_set_size_type(&panel->base, DJUI_SVT_RELATIVE, DJUI_SVT_RELATIVE);
    djui_base_set_size(&panel->base, 0.94f, 1.0f);
    djui_base_set_alignment(&panel->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);

    sEnhancedHistorySearch = djui_searchbox_create(body, djui_panel_chat_history_search_changed);

    sEnhancedHistoryInfo = djui_text_create(body, "");
    djui_base_set_size_type(&sEnhancedHistoryInfo->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sEnhancedHistoryInfo->base, 1.0f, 18);
    djui_base_set_color(&sEnhancedHistoryInfo->base, 235, 235, 235, 255);

    sEnhancedHistoryResults = djui_text_create(body, "");
    djui_base_set_size_type(&sEnhancedHistoryResults->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sEnhancedHistoryResults->base, 1.0f, 82);
    djui_base_set_color(&sEnhancedHistoryResults->base, 255, 255, 255, 255);
    djui_text_set_alignment(sEnhancedHistoryResults, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);

    djui_button_create(body, "Limpar histórico", DJUI_BUTTON_STYLE_NORMAL, djui_panel_chat_history_clear);
    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);

    djui_panel_add(caller, panel, NULL);
    djui_panel_chat_history_update();
}

static void djui_panel_personalization_create(struct DjuiBase* caller) {
    djui_themes_init();
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Personalização", false);
    djui_base_set_size_type(&panel->base, DJUI_SVT_RELATIVE, DJUI_SVT_RELATIVE);
    djui_base_set_size(&panel->base, 0.94f, 1.0f);
    djui_base_set_alignment(&panel->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);

    djui_checkbox_create(body, "Ocultar HUD (F6)", &configEnhancedHudHidden, djui_panel_personalization_save);

    char* hudScaleChoices[4] = { "75%", "85%", "95%", "100%" };
    djui_selectionbox_create(body, "Tamanho do HUD", hudScaleChoices, 4, &configEnhancedHudScale, djui_panel_personalization_save);

    char* retroFilterChoices[3] = { "Desativado", "CRT", "VHS" };
    djui_selectionbox_create(body, "Filtro retrô", retroFilterChoices, 3, &configEnhancedRetroFilter, djui_panel_personalization_save);

    char* themeChoices[DJUI_THEME_MAX];
    for (int i = 0; i < DJUI_THEME_MAX; i++) {
        themeChoices[i] = (char*)gDjuiThemes[i]->name;
    }
    djui_selectionbox_create(body, "Tema da interface", themeChoices, DJUI_THEME_MAX, &configDjuiTheme, djui_panel_personalization_theme_change);

    djui_button_create(body, "Histórico do Chat", DJUI_BUTTON_STYLE_NORMAL, djui_panel_chat_history_create);
    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);

    djui_panel_add(caller, panel, NULL);
}

static void djui_panel_enchanted_on_destroy(UNUSED struct DjuiBase* base) {
    djui_theme_clear_override();
}

void djui_panel_enchanted_create(struct DjuiBase* caller) {
    djui_theme_set_override(DJUI_THEME_GALAXY);
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx(DLANG(OPTIONS, ENCHANTED), false);
    djui_base_set_size_type(&panel->base, DJUI_SVT_RELATIVE, DJUI_SVT_RELATIVE);
    djui_base_set_size(&panel->base, 0.94f, 1.0f);
    djui_base_set_alignment(&panel->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 8);
    djui_button_create(body, "Fmods", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_create);
    djui_button_create(body, "TAB", DJUI_BUTTON_STYLE_NORMAL, djui_panel_tab_settings_create);
    djui_button_create(body, "CoopResenha", DJUI_BUTTON_STYLE_NORMAL, djui_panel_coopresenha_create);
    djui_button_create(body, "Personalização", DJUI_BUTTON_STYLE_NORMAL, djui_panel_personalization_create);
    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);

    struct DjuiPanel* addedPanel = djui_panel_add(caller, panel, NULL);
    addedPanel->on_panel_destroy = djui_panel_enchanted_on_destroy;
}
