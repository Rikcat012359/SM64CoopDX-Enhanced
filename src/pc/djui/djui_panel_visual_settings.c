#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_theme.h"
#include "djui_rect.h"
#include "djui_panel_visual_settings.h"
#include "djui_panel_menu_options.h"
#include "pc/configfile.h"

static struct DjuiRect* sThemePreviewRect = NULL;
static struct DjuiText* sThemePreviewText = NULL;

static void djui_panel_visual_settings_apply(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
}

static void djui_panel_visual_settings_back(struct DjuiBase* caller) {
    djui_panel_menu_back(caller);
}

static void djui_panel_visual_settings_theme_change(UNUSED struct DjuiBase* caller) {
    if (configDjuiTheme >= DJUI_THEME_MAX) {
        configDjuiTheme = DJUI_THEME_DARK;
    }

    struct DjuiTheme* theme = gDjuiThemes[configDjuiTheme];
    if (sThemePreviewRect != NULL && sThemePreviewText != NULL) {
        struct DjuiColor rectColor = theme->threePanels.rectColor;
        struct DjuiColor borderColor = theme->threePanels.borderColor;
        struct DjuiColor textColor = theme->interactables.textColor;
        djui_base_set_color(&sThemePreviewRect->base, rectColor.r, rectColor.g, rectColor.b, rectColor.a);
        djui_base_set_border_color(&sThemePreviewRect->base, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
        djui_base_set_color(&sThemePreviewText->base, textColor.r, textColor.g, textColor.b, textColor.a);
        djui_text_set_text(sThemePreviewText, theme->name);
    }

    configfile_save(configfile_name());
}

static void djui_panel_visual_settings_apply_theme(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
    djui_panel_menu_options_apply_theme();
}

static void djui_panel_visual_settings_hud_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("HUD e Filtros", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);

    djui_checkbox_create(body, "Ocultar HUD (atalho F9)", &configEnhancedHideHud, djui_panel_visual_settings_apply);

    char* hudScaleChoices[3] = { "100% (original)", "90%", "80%" };
    djui_selectionbox_create(body, "Tamanho do HUD", hudScaleChoices, 3, &configEnhancedHudScale, djui_panel_visual_settings_apply);

    char* retroFilterChoices[4] = { "Desativado", "CRT", "VHS", "Sépia" };
    djui_selectionbox_create(body, "Filtro retrô", retroFilterChoices, 4, &configEnhancedRetroFilter, djui_panel_visual_settings_apply);

    struct DjuiButton* backButton = djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_visual_settings_back);
    djui_base_set_size(&backButton->base, 1.0f, 44);

    djui_panel_add(caller, panel, NULL);
}

static void djui_panel_visual_settings_theme_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Tema da interface", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);

    djui_themes_init();
    char* themeChoices[DJUI_THEME_MAX];
    for (int i = 0; i < DJUI_THEME_MAX; i++) {
        themeChoices[i] = (char*)gDjuiThemes[i]->name;
    }
    djui_selectionbox_create(body, "Tema", themeChoices, DJUI_THEME_MAX, &configDjuiTheme, djui_panel_visual_settings_theme_change);

    sThemePreviewRect = djui_rect_create(body);
    djui_base_set_size_type(&sThemePreviewRect->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sThemePreviewRect->base, 1.0f, 34);
    djui_base_set_border_width(&sThemePreviewRect->base, 2);
    sThemePreviewText = djui_text_create(&sThemePreviewRect->base, gDjuiThemes[configDjuiTheme]->name);
    djui_base_set_size_type(&sThemePreviewText->base, DJUI_SVT_RELATIVE, DJUI_SVT_RELATIVE);
    djui_base_set_size(&sThemePreviewText->base, 1.0f, 1.0f);
    djui_text_set_alignment(sThemePreviewText, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_panel_visual_settings_theme_change(NULL);

    struct DjuiButton* applyButton = djui_button_create(body, "Aplicar tema", DJUI_BUTTON_STYLE_NORMAL, djui_panel_visual_settings_apply_theme);
    djui_base_set_size(&applyButton->base, 1.0f, 44);

    struct DjuiButton* backButton = djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_visual_settings_back);
    djui_base_set_size(&backButton->base, 1.0f, 44);

    djui_panel_add(caller, panel, NULL);
}

void djui_panel_visual_settings_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Aparência e HUD", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);

    struct DjuiButton* hudButton = djui_button_create(body, "HUD e Filtros", DJUI_BUTTON_STYLE_NORMAL, djui_panel_visual_settings_hud_create);
    djui_base_set_size(&hudButton->base, 1.0f, 44);

    struct DjuiButton* themeButton = djui_button_create(body, "Tema da interface", DJUI_BUTTON_STYLE_NORMAL, djui_panel_visual_settings_theme_create);
    djui_base_set_size(&themeButton->base, 1.0f, 44);

    struct DjuiButton* backButton = djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_visual_settings_back);
    djui_base_set_size(&backButton->base, 1.0f, 44);

    djui_panel_add(caller, panel, NULL);
}
