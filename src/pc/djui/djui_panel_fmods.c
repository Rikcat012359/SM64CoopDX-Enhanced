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
#include "pc/mods/mod_cache.h"
#include "pc/network/network.h"
#include "pc/pc_main.h"
#include "pc/lua/smlua.h"
#include "pc/configfile.h"
#include "pc/djui/djui_popup.h"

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

static bool djui_panel_fmods_in_match(void) {
    return !gDjuiInMainMenu && gLuaState != NULL;
}

static bool djui_panel_fmods_can_reload(void) {
    return gDjuiInMainMenu && gNetworkType == NT_NONE && gLuaState == NULL;
}

static void djui_panel_fmods_commit_selections(void) {
    for (u16 i = 0; i < sFmodSelectionCount; ++i) {
        struct FmodSelection* selection = &sFmodSelections[i];
        if (!selection->mod) { continue; }
        selection->mod->enabled = selection->enabled;
        selection->originalEnabled = selection->enabled;
    }
    mods_update_selectable();
}

static bool djui_panel_fmods_has_active_disabled_selection(void) {
    for (u16 i = 0; i < sFmodSelectionCount; ++i) {
        struct FmodSelection* selection = &sFmodSelections[i];
        if (!selection->mod || selection->enabled) { continue; }
        for (u16 j = 0; j < gActiveMods.entryCount; ++j) {
            if (gActiveMods.entries[j] == selection->mod) {
                return true;
            }
        }
    }
    return false;
}

static void djui_panel_fmods_checkbox_changed(UNUSED struct DjuiBase* base) {
    // Outside a match there is no Apply button: persist each checkbox change.
    // During a match, keep the selection pending until Apply is pressed.
    if (!djui_panel_fmods_in_match()) {
        djui_panel_fmods_commit_selections();
        configfile_save(configfile_name());
    }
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
    djui_theme_clear_override();
    djui_panel_fmods_release_selections();
    mods_update_selectable();
    sFmodsPaginated = NULL;
    free(threePanel);
}

static void djui_panel_fmods_exit(UNUSED struct DjuiBase* caller) {
    // During a match, un-applied checkbox changes are discarded. Outside a
    // match, checkbox changes were already persisted individually.
    mods_update_selectable();
    djui_panel_menu_back(caller);
}

static void djui_panel_fmods_reload(UNUSED struct DjuiBase* caller) {
    if (!djui_panel_fmods_can_reload()) {
        djui_popup_create("Saia da sala e volte ao menu principal para recarregar os Fmods.", 4);
        return;
    }

    // Re-scan the folder while no session is active. The normal game
    // startup path will activate the selected mods when a match begins.
    mods_refresh_local();
    mods_update_selectable();
    mod_cache_save();

    djui_base_destroy_children(&sFmodsPaginated->layout->base);
    djui_panel_fmods_add_entries(&sFmodsPaginated->layout->base);
    djui_paginated_calculate_height(sFmodsPaginated);
    djui_popup_create("Lista de Fmods recarregada.", 2);
}

static void djui_panel_fmods_apply(struct DjuiBase* caller) {
    if (!djui_panel_fmods_in_match()) {
        djui_popup_create("O botão Aplicar só fica disponível durante uma partida.", 4);
        return;
    }

    bool hasActiveDisabledSelection = djui_panel_fmods_has_active_disabled_selection();
    djui_panel_fmods_commit_selections();
    u16 appliedCount = mods_apply_force_mods();
    u16 failedCount = mods_get_last_force_mod_apply_failures();
    configfile_save(configfile_name());

    if (appliedCount > 0 && failedCount > 0) {
        char message[256] = { 0 };
        snprintf(message, sizeof(message),
            "%u Fmod(s) executado(s); %u não carregou(aram). Confira se o mod tem main.lua na raiz ou se o arquivo .lua está diretamente em fmods.", (u32)appliedCount, (u32)failedCount);
        djui_popup_create(message, 7);
    } else if (appliedCount > 0) {
        char message[256] = { 0 };
        snprintf(message, sizeof(message),
            "%u Fmod(s) executado(s). O host não precisa baixá-los. Para sincronizar entre clientes, todos precisam do mesmo Fmod na mesma pasta.", (u32)appliedCount);
        djui_popup_create(message, 6);
    } else if (failedCount > 0) {
        char message[256] = { 0 };
        snprintf(message, sizeof(message),
            "%u Fmod(s) selecionado(s), mas nenhum script foi executado. Verifique main.lua na raiz da pasta ou use um arquivo .lua diretamente em fmods.", (u32)failedCount);
        djui_popup_create(message, 7);
    } else if (hasActiveDisabledSelection) {
        djui_popup_create("Os Fmods já carregados não podem ser descarregados no meio da partida. A desativação vale na próxima partida.", 6);
    } else {
        djui_popup_create("Nenhum Fmod novo para ativar. Os Fmods selecionados já estão ativos.", 4);
    }

    djui_panel_menu_back(caller);
}

void djui_panel_fmods_create(struct DjuiBase* caller) {
    djui_theme_set_override(DJUI_THEME_MARIO);
    struct DjuiThreePanel* panel = djui_panel_menu_create(DLANG(OPTIONS, ENCHANTED), true);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        sFmodsPaginated = djui_paginated_create(body, 8);
        sFmodsPaginated->showMaxCount = true;
        djui_panel_fmods_add_entries(&sFmodsPaginated->layout->base);
        djui_paginated_calculate_height(sFmodsPaginated);

        struct DjuiRect* buttonRow = djui_rect_container_create(body, 56);
        struct DjuiButton* exitButton = djui_button_create(&buttonRow->base, "Sair", DJUI_BUTTON_STYLE_BACK, djui_panel_fmods_exit);
        djui_base_set_size(&exitButton->base, 0.48f, 48);
        djui_base_set_alignment(&exitButton->base, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);

        if (djui_panel_fmods_in_match()) {
            struct DjuiButton* applyButton = djui_button_create(&buttonRow->base, "Aplicar", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_apply);
            djui_base_set_size(&applyButton->base, 0.48f, 48);
            djui_base_set_alignment(&applyButton->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_CENTER);
        } else if (djui_panel_fmods_can_reload()) {
            struct DjuiButton* reloadButton = djui_button_create(&buttonRow->base, "Recarregar", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_reload);
            djui_base_set_size(&reloadButton->base, 0.48f, 48);
            djui_base_set_alignment(&reloadButton->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_CENTER);
        }
    }

    panel->base.destroy = djui_panel_fmods_panel_destroy;
    djui_panel_add(caller, panel, NULL);
}
