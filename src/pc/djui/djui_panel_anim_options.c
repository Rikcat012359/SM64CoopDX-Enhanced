#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_fmods.h"

void djui_panel_anim_options_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("Opções de Anim", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        djui_button_create(body, "Fmods", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_create);

        struct DjuiText* message = djui_text_create(body, "Memórias em desenvolvimento");
        djui_base_set_size_type(&message->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&message->base, 1.0f, 48);
        djui_text_set_alignment(message, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
        djui_text_set_drop_shadow(message, 64, 64, 64, 100);

        djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);
    }
    djui_panel_add(caller, panel, NULL);
}
