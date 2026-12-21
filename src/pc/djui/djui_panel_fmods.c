#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_paginated.h"
#include "djui_checkbox.h"
#include "pc/mods/mods.h"
#include "pc/mods/mods_utils.h"
#include "pc/lua/smlua.h"
#include "pc/network/network.h"
#include "pc/pc_main.h"
#include "pc/djui/djui_popup.h"
#include "data/dynos.c.h"

struct FmodSelection {
    struct Mod* mod;
    struct DjuiCheckbox* checkbox;
    bool enabled;
    bool originalEnabled;
};

static struct FmodSelection* sFmodSelections = NULL;
static u16 sFmodSelectionCount = 0;
static struct DjuiPaginated* sFmodsPaginated = NULL;
static bool sMissingAnimTesterValue = false;

static void djui_panel_fmods_release_selections(void) {
    free(sFmodSelections);
    sFmodSelections = NULL;
    sFmodSelectionCount = 0;
}

static bool djui_panel_fmods_has_anim_tester(void) {
    for (u16 i = 0; i < gLocalMods.entryCount; ++i) {
        struct Mod* mod = gLocalMods.entries[i];
        if (!mod || !mod->isForceMod) { continue; }
        if (strstr(mod->name, "Anim-Tester") || strstr(mod->relativePath, "Anim-Tester")) {
            return true;
        }
    }
    return false;
}

static void djui_panel_fmods_update_preview(void) {
    // Preview compatibility against the pending selection without committing
    // the actual enabled flags until the user presses Apply.
    for (u16 i = 0; i < gLocalMods.entryCount; ++i) {
        struct Mod* mod = gLocalMods.entries[i];
        if (!mod || !mod->isForceMod) { continue; }
        for (u16 j = 0; j < sFmodSelectionCount; ++j) {
            if (sFmodSelections[j].mod == mod) {
                mod->enabled = sFmodSelections[j].enabled;
                break;
            }
        }
    }

    mods_update_selectable();

    for (u16 i = 0; i < sFmodSelectionCount; ++i) {
        struct FmodSelection* selection = &sFmodSelections[i];
        if (!selection->mod) { continue; }
        if (selection->checkbox) {
            djui_base_set_enabled(&selection->checkbox->base, selection->mod->selectable);
        }
        selection->mod->enabled = selection->originalEnabled;
    }
}

static void djui_panel_fmods_checkbox_changed(UNUSED struct DjuiBase* base) {
    djui_panel_fmods_update_preview();
}

static void djui_panel_fmods_add_entries(struct DjuiBase* layoutBase) {
    djui_panel_fmods_release_selections();

    for (u16 i = 0; i < gLocalMods.entryCount; ++i) {
        if (gLocalMods.entries[i] && gLocalMods.entries[i]->isForceMod) {
            sFmodSelectionCount++;
        }
    }

    if (sFmodSelectionCount > 0) {
        sFmodSelections = calloc(sFmodSelectionCount, sizeof(struct FmodSelection));
        if (!sFmodSelections) {
            sFmodSelectionCount = 0;
            struct DjuiText* error = djui_text_create(layoutBase, "Não foi possível carregar a lista de Fmods.");
            djui_text_set_alignment(error, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
            return;
        }

        u16 selectionIndex = 0;
        for (u16 i = 0; i < gLocalMods.entryCount; ++i) {
            struct Mod* mod = gLocalMods.entries[i];
            if (!mod || !mod->isForceMod) { continue; }

            sFmodSelections[selectionIndex].mod = mod;
            sFmodSelections[selectionIndex].enabled = mod->enabled;
            sFmodSelections[selectionIndex].originalEnabled = mod->enabled;
            sFmodSelections[selectionIndex].checkbox = djui_checkbox_create(
                layoutBase, mod->name, &sFmodSelections[selectionIndex].enabled,
                djui_panel_fmods_checkbox_changed);
            sFmodSelections[selectionIndex].checkbox->base.tag = selectionIndex;
            selectionIndex++;
        }
    } else {
        struct DjuiText* empty = djui_text_create(layoutBase, "Nenhum Fmod encontrado na pasta fmods.");
        djui_text_set_alignment(empty, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    }

    if (!djui_panel_fmods_has_anim_tester()) {
        struct DjuiCheckbox* missing = djui_checkbox_create(layoutBase, "Anim-Tester (não instalado)", &sMissingAnimTesterValue, NULL);
        djui_base_set_enabled(&missing->base, false);
    }

    djui_panel_fmods_update_preview();
}

static void djui_panel_fmods_panel_destroy(struct DjuiBase* base) {
    struct DjuiThreePanel* threePanel = (struct DjuiThreePanel*)base;
    djui_panel_fmods_release_selections();
    mods_update_selectable();
    sFmodsPaginated = NULL;
    free(threePanel);
}

static bool djui_panel_fmods_can_apply(void) {
    return gNetworkType == NT_NONE && gDjuiInMainMenu;
}

static void djui_panel_fmods_apply_runtime(void) {
    // Rebuild the Lua/DynOS state only from the main menu. Doing this during a
    // network session would leave already-connected peers on the old mod set.
    smlua_shutdown();
    dynos_mod_shutdown();
    mods_clear(&gActiveMods);
    mods_activate(&gLocalMods);
    dynos_gfx_init();
    smlua_init();
}

static void djui_panel_fmods_exit(UNUSED struct DjuiBase* caller) {
    // The pending checkbox state is intentionally discarded.
    mods_update_selectable();
    djui_panel_menu_back(caller);
}

static void djui_panel_fmods_reload(UNUSED struct DjuiBase* caller) {
    if (!djui_panel_fmods_can_apply()) {
        djui_popup_create("Volte ao menu principal para recarregar os Fmods com segurança.", 4);
        return;
    }

    // Clear active references before mods_refresh_local replaces gLocalMods.
    smlua_shutdown();
    dynos_mod_shutdown();
    mods_clear(&gActiveMods);
    mods_refresh_local();
    mods_update_selectable();
    mods_activate(&gLocalMods);
    dynos_gfx_init();
    smlua_init();

    djui_base_destroy_children(&sFmodsPaginated->layout->base);
    djui_panel_fmods_add_entries(&sFmodsPaginated->layout->base);
    djui_paginated_calculate_height(sFmodsPaginated);
    djui_popup_create("Lista de Fmods recarregada.", 2);
}

static void djui_panel_fmods_apply(struct DjuiBase* caller) {
    if (!djui_panel_fmods_can_apply()) {
        djui_popup_create("Para aplicar Fmods, volte ao menu principal e saia da partida.", 4);
        return;
    }

    for (u16 i = 0; i < sFmodSelectionCount; ++i) {
        if (sFmodSelections[i].mod) {
            sFmodSelections[i].mod->enabled = sFmodSelections[i].enabled;
        }
    }
    mods_update_selectable();
    djui_panel_fmods_apply_runtime();
    djui_popup_create("Fmods aplicados.", 2);
    djui_panel_menu_back(caller);
}

void djui_panel_fmods_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("Fmods", true);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        sFmodsPaginated = djui_paginated_create(body, 8);
        sFmodsPaginated->showMaxCount = true;
        djui_panel_fmods_add_entries(&sFmodsPaginated->layout->base);
        djui_paginated_calculate_height(sFmodsPaginated);

        struct DjuiRect* buttonRow = djui_rect_container_create(body, 56);
        struct DjuiButton* exitButton = djui_button_create(&buttonRow->base, "Sair", DJUI_BUTTON_STYLE_BACK, djui_panel_fmods_exit);
        struct DjuiButton* reloadButton = djui_button_create(&buttonRow->base, "Recarregar", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_reload);
        struct DjuiButton* applyButton = djui_button_create(&buttonRow->base, "Aplicar", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_apply);
        djui_base_set_size(&exitButton->base, 0.31f, 48);
        djui_base_set_alignment(&exitButton->base, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);
        djui_base_set_size(&reloadButton->base, 0.31f, 48);
        djui_base_set_alignment(&reloadButton->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
        djui_base_set_size(&applyButton->base, 0.31f, 48);
        djui_base_set_alignment(&applyButton->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_CENTER);
    }

    panel->base.destroy = djui_panel_fmods_panel_destroy;
    djui_panel_add(caller, panel, NULL);
}
