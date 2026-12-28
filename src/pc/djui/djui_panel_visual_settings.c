#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_theme.h"
#include "djui_panel_visual_settings.h"
#include "pc/configfile.h"

static void djui_panel_visual_settings_apply(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
}

static void djui_panel_visual_settings_back(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
    djui_panel_menu_back(NULL);
}

void djui_panel_visual_settings_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Aparência e HUD", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);

    djui_checkbox_create(body, "Ocultar HUD (atalho F9)", &configEnhancedHideHud, djui_panel_visual_settings_apply);

    struct DjuiText* hudHint = djui_text_create(body, "F9 alterna o HUD durante a partida. Se F9 estiver atribuído a outro comando, o atalho não interfere.");
    djui_base_set_size_type(&hudHint->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&hudHint->base, 1.0f, 42);
    djui_base_set_color(&hudHint->base, 190, 190, 190, 255);
    djui_text_set_alignment(hudHint, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);

    char* hudScaleChoices[3] = { "100% (original)", "90%", "80%" };
    djui_selectionbox_create(body, "Tamanho do HUD", hudScaleChoices, 3, &configEnhancedHudScale, djui_panel_visual_settings_apply);

    char* retroFilterChoices[4] = { "Desativado", "CRT", "VHS", "Sépia" };
    djui_selectionbox_create(body, "Filtro retrô", retroFilterChoices, 4, &configEnhancedRetroFilter, djui_panel_visual_settings_apply);

    djui_themes_init();
    char* themeChoices[DJUI_THEME_MAX];
    for (int i = 0; i < DJUI_THEME_MAX; i++) {
        themeChoices[i] = (char*)gDjuiThemes[i]->name;
    }
    djui_selectionbox_create(body, "Tema da interface", themeChoices, DJUI_THEME_MAX, &configDjuiTheme, djui_panel_visual_settings_apply);

    struct DjuiText* themeHint = djui_text_create(body, "O menu Enchanted continua usando Galaxy. O tema escolhido vale para os demais menus.");
    djui_base_set_size_type(&themeHint->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&themeHint->base, 1.0f, 36);
    djui_base_set_color(&themeHint->base, 190, 190, 190, 255);
    djui_text_set_alignment(themeHint, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);

    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_visual_settings_back);

    djui_panel_add(caller, panel, NULL);
}
