#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_menu_options.h"
#include "djui_panel_options.h"
#include "djui_panel_language.h"
#include "djui_panel_info.h"
#include "pc/utils/misc.h"
#include "pc/configfile.h"
#include "pc/lua/smlua_hooks.h"
#include "pc/network/network.h"
#include "pc/pc_main.h"
#include "pc/mods/mods.h"
#include <string.h>
#include "pc/djui/djui_popup.h"
#include "djui_panel_fmods.h"
#include "game/hardcoded.h"
#if defined(_WIN32)
#include <windows.h>
#endif

static bool djui_panel_misc_anim_tester_is_active(void) {
    for (u16 i = 0; i < gActiveMods.entryCount; ++i) {
        struct Mod* mod = gActiveMods.entries[i];
        if (!mod) { continue; }
        if (strstr(mod->name, "Anim-Tester") || strstr(mod->relativePath, "Anim-Tester")) {
            return true;
        }
    }
    return false;
}

static void djui_panel_misc_open_anim_menu(UNUSED struct DjuiBase* caller) {
    struct NetworkPlayer* localPlayer = gNetworkPlayerLocal;
    if (gDjuiInMainMenu || localPlayer == NULL || !localPlayer->connected ||
        !localPlayer->currLevelSyncValid || !localPlayer->currAreaSyncValid) {
        djui_popup_create("Entre em uma sala e aguarde a sincronização para abrir o Menu do Anim.", 3);
        return;
    }

    if (!djui_panel_misc_anim_tester_is_active()) {
        djui_popup_create("Anim-Tester não está ativo. Ative-o em Fmods e entre novamente na sala.", 4);
        return;
    }

    // Anim-Tester owns its own HUD and controls. Invoke its original command
    // rather than duplicating or replacing its Lua interface. The hook return
    // value is the Lua callback's result, not a command-found indicator.
    smlua_call_chat_command_hook("/anim-test");
}

static void djui_panel_options_open_user_folder(UNUSED struct DjuiBase* caller) {
    open_folder(fs_get_write_path(""));
}

#ifdef DEVELOPMENT
void djui_panel_options_debug_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create(DLANG(MISC, DEBUG_TITLE), false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        djui_checkbox_create(body, DLANG(MISC, FIXED_COLLISIONS), (bool*)&gLevelValues.fixCollisionBugs, NULL);
        djui_checkbox_create(body, DLANG(MISC, LUA_PROFILER), &configLuaProfiler, NULL);
        djui_checkbox_create(body, DLANG(MISC, CTX_PROFILER), &configCtxProfiler, NULL);
        djui_checkbox_create(body, DLANG(MISC, DEBUG_PRINT), &configDebugPrint, NULL);
        djui_checkbox_create(body, DLANG(MISC, DEBUG_INFO), &configDebugInfo, NULL);
        djui_checkbox_create(body, DLANG(MISC, DEBUG_ERRORS), &configDebugError, NULL);

#ifndef HANDHELD
#if defined(_WIN32)
        djui_button_create(body, DLANG(OPTIONS, APPDATA), DJUI_BUTTON_STYLE_NORMAL, djui_panel_options_open_user_folder);
#elif __linux__ || __APPLE__ || __MACH__
        djui_button_create(body, DLANG(OPTIONS, USER_FOLDER), DJUI_BUTTON_STYLE_NORMAL, djui_panel_options_open_user_folder);
#endif
#endif
        djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);
    }

    djui_panel_add(caller, panel, NULL);
}
#endif

void djui_panel_misc_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create(DLANG(MISC, MISC_TITLE), false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        djui_checkbox_create(body, DLANG(DISPLAY, SHOW_PING), &configShowPing, NULL);
        djui_checkbox_create(body, DLANG(MISC, DISABLE_POPUPS), &configDisablePopups, NULL);
#ifndef DEVELOPMENT
        djui_checkbox_create(body, DLANG(MISC, LUA_PROFILER), &configLuaProfiler, NULL);
#endif

        djui_button_create(body, DLANG(MISC, LANGUAGE), DJUI_BUTTON_STYLE_NORMAL, djui_panel_language_create);
        djui_button_create(body, DLANG(MISC, MENU_OPTIONS), DJUI_BUTTON_STYLE_NORMAL, djui_panel_main_menu_create);
        djui_button_create(body, DLANG(MISC, INFORMATION), DJUI_BUTTON_STYLE_NORMAL, djui_panel_info_create);
        djui_button_create(body, "Menu do Anim", DJUI_BUTTON_STYLE_NORMAL, djui_panel_misc_open_anim_menu);
        if (gDjuiInMainMenu) {
            djui_button_create(body, "Fmods", DJUI_BUTTON_STYLE_NORMAL, djui_panel_fmods_create);
        }
#ifdef DEVELOPMENT
        djui_button_create(body, DLANG(MISC, DEBUG), DJUI_BUTTON_STYLE_NORMAL, djui_panel_options_debug_create);
#endif

#ifndef DEVELOPMENT
#ifndef HANDHELD
#if defined(_WIN32)
        djui_button_create(body, DLANG(OPTIONS, APPDATA), DJUI_BUTTON_STYLE_NORMAL, djui_panel_options_open_user_folder);
#elif __linux__ || __APPLE__ || __MACH__
        djui_button_create(body, DLANG(OPTIONS, USER_FOLDER), DJUI_BUTTON_STYLE_NORMAL, djui_panel_options_open_user_folder);
#endif
#endif
#endif
        djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);
    }

    djui_panel_add(caller, panel, NULL);
}
