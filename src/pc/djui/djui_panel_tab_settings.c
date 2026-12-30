#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_tab_settings.h"
#include "djui_panel_tab_text_settings.h"
#include "djui_paginated.h"
#include "pc/configfile.h"

static void djui_panel_tab_settings_changed(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
}

static void djui_panel_tab_settings_back(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
    djui_panel_menu_back(caller);
}

void djui_panel_tab_settings_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Configurações do TAB", true);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    struct DjuiPaginated* settings = djui_paginated_create(body, 8);
    struct DjuiBase* layout = &settings->layout->base;

    djui_checkbox_create(layout, "Mostrar barras de ping", &configShowPing, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar ping numérico (ms)", &configTabShowNumericPing, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar jogadores e vagas", &configTabShowPlayerCount, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar estado e latência da conexão", &configTabShowConnectionState, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Destacar o host", &configTabHighlightHost, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Destacar meu jogador", &configTabHighlightLocalPlayer, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar descrição dos jogadores", &configTabShowDescription, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar localização dos jogadores", &configTabShowLocation, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar ato atual", &configTabShowAct, djui_panel_tab_settings_changed);
    djui_checkbox_create(layout, "Mostrar botão para copiar nome", &configTabShowCopyButton, djui_panel_tab_settings_changed);

    char* tabThemeChoices[DJUI_THEME_MAX + 1] = {
        "Seguir tema DJUI", "Light", "Dark", "File Select", "Mario",
        "Odyssey", "Luigi", "Peach", "Wario", "Sunshine", "Galaxy", "Alto contraste"
    };
    djui_selectionbox_create(layout, "Cor do TAB", tabThemeChoices, DJUI_THEME_MAX + 1, &configTabColorTheme, djui_panel_tab_settings_changed);

    char* playerThemeChoices[DJUI_THEME_MAX + 1] = {
        "Seguir Cor do TAB", "Light", "Dark", "File Select", "Mario",
        "Odyssey", "Luigi", "Peach", "Wario", "Sunshine", "Galaxy", "Alto contraste"
    };
    djui_selectionbox_create(layout, "Cor dos players", playerThemeChoices, DJUI_THEME_MAX + 1, &configTabPlayerColorTheme, djui_panel_tab_settings_changed);

    char* styleChoices[3] = { "Clássico", "Compacto", "Cartões" };
    djui_selectionbox_create(layout, "Estilo do TAB", styleChoices, 3, &configTabStyle, djui_panel_tab_settings_changed);

    char* iconModeChoices[2] = { "Ícones originais", "Recolorir partes da paleta" };
    djui_selectionbox_create(layout, "Ícones dos jogadores", iconModeChoices, 2, &configTabIconMode, djui_panel_tab_settings_changed);

    djui_paginated_calculate_height(settings);

    struct DjuiRect* buttonRow = djui_rect_container_create(body, 56);
    struct DjuiButton* textButton = djui_button_create(&buttonRow->base, "Cores do texto", DJUI_BUTTON_STYLE_NORMAL, djui_panel_tab_text_settings_create);
    djui_base_set_size(&textButton->base, 0.48f, 48);
    djui_base_set_alignment(&textButton->base, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);

    struct DjuiButton* backButton = djui_button_create(&buttonRow->base, "Voltar", DJUI_BUTTON_STYLE_BACK, djui_panel_tab_settings_back);
    djui_base_set_size(&backButton->base, 0.48f, 48);
    djui_base_set_alignment(&backButton->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_CENTER);

    djui_panel_add(caller, panel, NULL);
}
