#include <stdio.h>
#include <string.h>
#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_coopresenha.h"
#include "pc/coopresenha.h"

static struct DjuiText* sCoopResenhaStatus = NULL;
static char sLastCoopResenhaStatus[192] = { 0 };

static void djui_panel_coopresenha_on_destroy(UNUSED struct DjuiBase* base) {
    sCoopResenhaStatus = NULL;
    sLastCoopResenhaStatus[0] = '\0';
}

static void djui_panel_coopresenha_open(UNUSED struct DjuiBase* base) {
    coopresenha_open();
}

static void djui_panel_coopresenha_close(UNUSED struct DjuiBase* base) {
    coopresenha_close();
}

void djui_panel_coopresenha_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("CoopResenha", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);

    struct DjuiText* info = djui_text_create(body,
        "Abra o CoopResenha completo dentro da janela do Enhanced.\n"
        "Entre com seu nome e senha normalmente, sem abrir outro navegador.\n"
        "Mensagens, conversas privadas, comunidades, anexos, enquetes e chamadas usam o cliente atual.\n"
        "Ctrl+Shift+F10 mostra ou oculta o chat.");
    djui_base_set_size_type(&info->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&info->base, 1.0f, 112.0f);
    djui_base_set_color(&info->base, 214, 224, 240, 255);
    djui_text_set_alignment(info, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);

    sCoopResenhaStatus = djui_text_create(body, coopresenha_get_status());
    djui_base_set_size_type(&sCoopResenhaStatus->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&sCoopResenhaStatus->base, 1.0f, 42.0f);
    djui_base_set_color(&sCoopResenhaStatus->base, 135, 200, 255, 255);
    djui_text_set_alignment(sCoopResenhaStatus, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    snprintf(sLastCoopResenhaStatus, sizeof(sLastCoopResenhaStatus), "%s", coopresenha_get_status());

    struct DjuiRect* row = djui_rect_container_create(body, 44.0f);
    {
        struct DjuiButton* open = djui_button_create(&row->base, "Abrir CoopResenha", DJUI_BUTTON_STYLE_NORMAL,
            djui_panel_coopresenha_open);
        djui_base_set_size(&open->base, 0.485f, 40.0f);
        djui_base_set_alignment(&open->base, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);

        struct DjuiButton* close = djui_button_create(&row->base, "Fechar CoopResenha", DJUI_BUTTON_STYLE_BACK,
            djui_panel_coopresenha_close);
        djui_base_set_size(&close->base, 0.485f, 40.0f);
        djui_base_set_alignment(&close->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
    }

    djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);

    struct DjuiPanel* addedPanel = djui_panel_add(caller, panel, NULL);
    addedPanel->on_panel_destroy = djui_panel_coopresenha_on_destroy;
}

void djui_panel_coopresenha_update(void) {
    if (sCoopResenhaStatus == NULL) { return; }
    const char* status = coopresenha_get_status();
    if (status == NULL || strcmp(status, sLastCoopResenhaStatus) == 0) { return; }
    snprintf(sLastCoopResenhaStatus, sizeof(sLastCoopResenhaStatus), "%s", status);
    djui_text_set_text(sCoopResenhaStatus, sLastCoopResenhaStatus);
}
