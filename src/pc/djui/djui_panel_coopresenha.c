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

static void djui_panel_coopresenha_enable(UNUSED struct DjuiBase* base) {
    coopresenha_init();
}

static void djui_panel_coopresenha_disable(UNUSED struct DjuiBase* base) {
    coopresenha_disconnect();
}

void djui_panel_coopresenha_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx("CoopResenha", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);

    struct DjuiText* info = djui_text_create(body,
        "Receba mensagens do CoopResenha dentro do Enhanced.\\n"
        "Mantenha o CoopResenha aberto no mesmo computador.\\n"
        "A integração usa apenas uma conexão local; não precisa digitar sua senha no jogo.");
    djui_base_set_size_type(&info->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&info->base, 1.0f, 86.0f);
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
        struct DjuiButton* enable = djui_button_create(&row->base, "Ativar ponte", DJUI_BUTTON_STYLE_NORMAL,
            djui_panel_coopresenha_enable);
        djui_base_set_size(&enable->base, 0.485f, 40.0f);
        djui_base_set_alignment(&enable->base, DJUI_HALIGN_LEFT, DJUI_VALIGN_TOP);

        struct DjuiButton* disable = djui_button_create(&row->base, "Desconectar", DJUI_BUTTON_STYLE_BACK,
            djui_panel_coopresenha_disable);
        djui_base_set_size(&disable->base, 0.485f, 40.0f);
        djui_base_set_alignment(&disable->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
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
