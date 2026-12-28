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

static void djui_panel_visual_settings_back(struct DjuiBase* caller) {
    configfile_save(configfile_name());
    djui_panel_menu_back(caller);
}

static void djui_panel_visual_settings_apply_theme(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
    djui_panel_menu_options_apply_theme();
}

void djui_panel_visual_settings_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Aparência e HUD", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 8);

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
    djui_selectionbox_create(body, "Tema da interface", themeChoices, DJUI_THEME_MAX, &configDjuiTheme, djui_panel_visual_settings_theme_change);

    sThemePreviewRect = djui_rect_create(body);
    djui_base_set_size_type(&sThemePreviewRect->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sThemePreviewRect->base, 1.0f, 34);
    djui_base_set_border_width(&sThemePreviewRect->base, 2);
    sThemePreviewText = djui_text_create(&sThemePreviewRect->base, gDjuiThemes[configDjuiTheme]->name);
    djui_base_set_size_type(&sThemePreviewText->base, DJUI_SVT_RELATIVE, DJUI_SVT_RELATIVE);
    djui_base_set_size(&sThemePreviewText->base, 1.0f, 1.0f);
    djui_text_set_alignment(sThemePreviewText, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_panel_visual_settings_theme_change(NULL);

    struct DjuiText* themeHint = djui_text_create(body, "Escolha o tema, confira a prévia e use Aplicar tema para atualizar os outros menus. O Enchanted continua em Galaxy.");
    djui_base_set_size_type(&themeHint->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&themeHint->base, 1.0f, 36);
    djui_base_set_color(&themeHint->base, 190, 190, 190, 255);
    djui_text_set_alignment(themeHint, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);

    djui_button_create(body, "Aplicar tema", DJUI_BUTTON_STYLE_NORMAL, djui_panel_visual_settings_apply_theme);
    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_visual_settings_back);

    djui_panel_add(caller, panel, NULL);
}
