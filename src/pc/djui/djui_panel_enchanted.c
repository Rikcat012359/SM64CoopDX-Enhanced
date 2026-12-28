#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_enchanted.h"
#include "djui_panel_fmods.h"
#include "djui_panel_tab_settings.h"
#include "djui_panel_visual_settings.h"
#include "djui_panel_chat_history.h"
#include "djui_theme.h"

static void djui_panel_enchanted_on_destroy(UNUSED struct DjuiBase* base) {
    djui_theme_clear_override();
}

void djui_panel_enchanted_create(struct DjuiBase* caller) {
    djui_theme_set_override(DJUI_THEME_GALAXY);
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx(DLANG(OPTIONS, ENCHANTED), false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_button_create(body, "Fmods", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_create);
    djui_button_create(body, "TAB", DJUI_BUTTON_STYLE_NORMAL, djui_panel_tab_settings_create);
    djui_button_create(body, "Aparência e HUD", DJUI_BUTTON_STYLE_NORMAL, djui_panel_visual_settings_create);
    djui_button_create(body, "Histórico do chat", DJUI_BUTTON_STYLE_NORMAL, djui_panel_chat_history_create);
    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);

    struct DjuiPanel* addedPanel = djui_panel_add(caller, panel, NULL);
    addedPanel->on_panel_destroy = djui_panel_enchanted_on_destroy;
}
