#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_tab_text_settings.h"
#include "djui_slider.h"
#include "pc/configfile.h"

static struct DjuiSlider* sNormalSliders[3] = { NULL };
static struct DjuiSlider* sPlayerSliders[3] = { NULL };
static struct DjuiText* sColorWarning = NULL;

static void djui_panel_tab_text_settings_update_controls(void) {
    bool normalEditable = configDjuiThemeFont <= 1 && configTabTextColorMode == 3;
    bool playerEditable = configDjuiThemeFont <= 1 && configTabPlayerTextColorMode == 4;
    for (int i = 0; i < 3; i++) {
        if (sNormalSliders[i] != NULL) { djui_base_set_enabled(&sNormalSliders[i]->base, normalEditable); }
        if (sPlayerSliders[i] != NULL) { djui_base_set_enabled(&sPlayerSliders[i]->base, playerEditable); }
    }

    bool colorized = configTabTextColorMode == 2 || configTabPlayerTextColorMode == 3;
    if (sColorWarning != NULL) {
        djui_base_set_visible(&sColorWarning->base, colorized);
        djui_text_set_text(sColorWarning,
            "A fonte Mario tem cores próprias por caractere; não é possível editar manualmente a cor enquanto esse modo estiver ativo.");
    }
}

static void djui_panel_tab_text_settings_changed(UNUSED struct DjuiBase* caller) {
    djui_panel_tab_text_settings_update_controls();
    configfile_save(configfile_name());
}

static void djui_panel_tab_text_settings_back(UNUSED struct DjuiBase* caller) {
    configfile_save(configfile_name());
    djui_panel_menu_back(caller);
}

void djui_panel_tab_text_settings_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("Cores do texto do TAB", true);
    struct DjuiBase* body = djui_three_panel_get_body(panel);

    char* normalChoices[4] = { "Cor do tema", "Aleatória", "Mario", "Personalizada" };
    djui_selectionbox_create(body, "Texto normal do TAB", normalChoices, 4,
        &configTabTextColorMode, djui_panel_tab_text_settings_changed);

    char* playerChoices[5] = { "Cor original do jogador", "Cor do tema", "Aleatória", "Mario", "Personalizada" };
    djui_selectionbox_create(body, "Texto dos jogadores", playerChoices, 5,
        &configTabPlayerTextColorMode, djui_panel_tab_text_settings_changed);

    sNormalSliders[0] = djui_slider_create(body, "Texto normal — Vermelho", &configTabTextR, 0, 255, djui_panel_tab_text_settings_changed);
    sNormalSliders[1] = djui_slider_create(body, "Texto normal — Verde", &configTabTextG, 0, 255, djui_panel_tab_text_settings_changed);
    sNormalSliders[2] = djui_slider_create(body, "Texto normal — Azul", &configTabTextB, 0, 255, djui_panel_tab_text_settings_changed);

    sPlayerSliders[0] = djui_slider_create(body, "Texto dos jogadores — Vermelho", &configTabPlayerTextR, 0, 255, djui_panel_tab_text_settings_changed);
    sPlayerSliders[1] = djui_slider_create(body, "Texto dos jogadores — Verde", &configTabPlayerTextG, 0, 255, djui_panel_tab_text_settings_changed);
    sPlayerSliders[2] = djui_slider_create(body, "Texto dos jogadores — Azul", &configTabPlayerTextB, 0, 255, djui_panel_tab_text_settings_changed);

    sColorWarning = djui_text_create(body, "");
    djui_base_set_size_type(&sColorWarning->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sColorWarning->base, 1.0f, 40.0f);
    djui_text_set_alignment(sColorWarning, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);

    struct DjuiText* fontInfo = djui_text_create(body,
        "Cores manuais: fontes Normal e Aliased. A lista de mods mantém texto branco.");
    djui_base_set_size_type(&fontInfo->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&fontInfo->base, 1.0f, 32.0f);
    djui_text_set_alignment(fontInfo, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);

    struct DjuiRect* buttonRow = djui_rect_container_create(body, 56);
    struct DjuiButton* backButton = djui_button_create(&buttonRow->base, "Voltar", DJUI_BUTTON_STYLE_BACK, djui_panel_tab_text_settings_back);
    djui_base_set_size(&backButton->base, 1.0f, 48);

    djui_panel_tab_text_settings_update_controls();
    djui_panel_add(caller, panel, NULL);
}
