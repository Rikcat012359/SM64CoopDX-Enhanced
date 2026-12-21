#include <stdlib.h>
#include <string.h>

#include "djui.h"
#include "djui_panel_menu.h"
#include "djui_panel_misc.h"
#include "djui_panel_modlist.h"
#include "djui_theme.h"
#include "pc/configfile.h"
#include "pc/mods/mods.h"
#include "pc/debuglog.h"

struct DjuiThreePanel* gDjuiModList = NULL;
static struct DjuiFlowLayout** sModRows = NULL;
static struct DjuiText** sModTexts = NULL;
static u16 sModRowCount = 0;
static u8 sModStyleApplied = 255;

void djui_panel_modlist_apply_tab_theme(struct DjuiTheme* theme) {
    if (theme == NULL) { return; }
    if (gDjuiModList != NULL && sModStyleApplied != configTabStyle) {
        sModStyleApplied = configTabStyle;
        f32 rowHeight = configTabStyle == 1 ? 24.0f : (configTabStyle == 2 ? 48.0f : 32.0f);
        f32 bodyHeight = (sModRowCount * rowHeight) + (sModRowCount ? (sModRowCount - 1) * 4 : 0);
        djui_three_panel_set_body_size(gDjuiModList, bodyHeight);
        djui_base_set_size(&gDjuiModList->base, 280, bodyHeight + (32 + 16) + 32 + 32);
        for (u16 i = 0; i < sModRowCount; i++) {
            if (sModRows != NULL && sModRows[i] != NULL) {
                djui_base_set_size(&sModRows[i]->base, 1.0f, rowHeight);
                djui_flow_layout_set_margin(sModRows[i], configTabStyle == 2 ? 7 : 8);
            }
            if (sModTexts != NULL && sModTexts[i] != NULL) {
                djui_base_set_size(&sModTexts[i]->base, 1.0f, rowHeight);
            }
        }
    }
    if (gDjuiModList != NULL) {
        djui_base_set_color(&gDjuiModList->base,
            theme->threePanels.rectColor.r, theme->threePanels.rectColor.g,
            theme->threePanels.rectColor.b, theme->threePanels.rectColor.a);
        djui_base_set_border_color(&gDjuiModList->base,
            theme->threePanels.borderColor.r, theme->threePanels.borderColor.g,
            theme->threePanels.borderColor.b, theme->threePanels.borderColor.a);
    }
    for (u16 i = 0; i < sModRowCount; i++) {
        if (sModRows != NULL && sModRows[i] != NULL) {
            struct DjuiColor color = theme->interactables.defaultRectColor;
            djui_base_set_color(&sModRows[i]->base, color.r, color.g, color.b, 128);
            djui_base_set_border_width(&sModRows[i]->base, configTabStyle == 2 ? 2.0f : 0.0f);
            djui_base_set_border_color(&sModRows[i]->base,
                theme->interactables.hoveredBorderColor.r,
                theme->interactables.hoveredBorderColor.g,
                theme->interactables.hoveredBorderColor.b, 255);
        }
        if (sModTexts != NULL && sModTexts[i] != NULL) {
            djui_base_set_color(&sModTexts[i]->base, 255, 255, 255, 255);
        }
    }
}

void djui_panel_modlist_create(UNUSED struct DjuiBase* caller) {
    int playerListWidth = 710;
    int modListWidth = 280;

    if (gDjuiModList != NULL) {
        djui_base_destroy(&gDjuiModList->base);
        gDjuiModList = NULL;
    }
    free(sModRows);
    free(sModTexts);
    sModRows = NULL;
    sModTexts = NULL;
    sModRowCount = 0;

    if (gActiveMods.entryCount == 0) { return; }

    f32 rowHeight = configTabStyle == 1 ? 24.0f : (configTabStyle == 2 ? 48.0f : 32.0f);
    f32 bodyHeight = (gActiveMods.entryCount * rowHeight) + (gActiveMods.entryCount - 1) * 4;
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx(DLANG(MODLIST, MODS), false);
    djui_three_panel_set_body_size(panel, bodyHeight);
    gDjuiModList = panel;

    djui_base_set_alignment(&panel->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_base_set_location_type(&panel->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
    djui_base_set_location(&panel->base, (playerListWidth + modListWidth) / 2 + 8, 0);
    djui_base_set_size_type(&panel->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&panel->base, modListWidth, bodyHeight + (32 + 16) + 32 + 32);
    djui_base_set_visible(&panel->base, false);

    sModRowCount = gActiveMods.entryCount;
    sModStyleApplied = configTabStyle;
    sModRows = calloc(sModRowCount, sizeof(*sModRows));
    sModTexts = calloc(sModRowCount, sizeof(*sModTexts));

    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);
    for (u16 i = 0; i < sModRowCount; i++) {
        struct Mod* mod = gActiveMods.entries[i];
        struct DjuiFlowLayout* row = djui_flow_layout_create(body);
        djui_base_set_size_type(&row->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&row->base, 1.0f, rowHeight);
        djui_flow_layout_set_flow_direction(row, DJUI_FLOW_DIR_RIGHT);
        djui_flow_layout_set_margin(row, configTabStyle == 2 ? 7 : 8);
        if (sModRows != NULL) { sModRows[i] = row; }

        struct DjuiText* text = djui_text_create(&row->base, mod ? mod->name : "");
        djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&text->base, 1.0f, rowHeight);
        djui_base_set_color(&text->base, 255, 255, 255, 255);
        if (sModTexts != NULL) { sModTexts[i] = text; }
    }

    struct DjuiTheme* tabTheme = configTabColorTheme == 0 ? djui_theme_get_current() :
        gDjuiThemes[configTabColorTheme - 1];
    djui_panel_modlist_apply_tab_theme(tabTheme);
}
