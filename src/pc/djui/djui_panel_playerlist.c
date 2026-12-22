#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <SDL2/SDL.h>

#include "djui.h"
#include "djui_panel_menu.h"
#include "djui_panel_playerlist.h"
#include "djui_panel_modlist.h"
#include "djui_theme.h"
#include "djui_unicode.h"
#include "djui_cursor.h"
#include "game/level_info.h"
#include "game/mario_misc.h"
#include "game/player_palette.h"
#include "pc/configfile.h"
#include "pc/network/network.h"
#include "pc/network/network_player.h"
#include "pc/lua/smlua.h"
#include "pc/utils/misc.h"
#include "pc/djui/djui_popup.h"

extern ALIGNED8 const u8 texture_hud_char_mario_head[];

extern ALIGNED8 const Texture texture_ping_empty[];
extern ALIGNED8 const Texture texture_ping_one[];
extern ALIGNED8 const Texture texture_ping_two[];
extern ALIGNED8 const Texture texture_ping_three[];
extern ALIGNED8 const Texture texture_ping_four[];
extern ALIGNED8 const Texture texture_ping_full[];

struct DjuiThreePanel* gDjuiPlayerList = NULL;
bool gAttemptingToOpenPlayerlist = false;

static struct DjuiFlowLayout* djuiRow[MAX_PLAYERS] = { 0 };
static struct DjuiImage* djuiHeadIconImages[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiHeadIconTexts[MAX_PLAYERS] = { 0 };
static struct DjuiImage* djuiPingImages[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextNames[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextDescriptions[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextLocations[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextAct[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextPingValues[MAX_PLAYERS] = { 0 };
static struct DjuiButton* djuiCopyButtons[MAX_PLAYERS] = { 0 };
static struct NetworkPlayer* sPlayersForRows[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextStatus = NULL;

u8 sPlayerListSize = 16;
u8 sPageIndex = 0;
static u8 sPlayer = 0;
static f32 sPlayerRowHeight = 32.0f;
static u8 sPlayerListStyleApplied = 255;

static struct DjuiTheme* playerlist_get_tab_theme(void) {
    u32 themeIndex = configTabColorTheme == 0 ? configDjuiTheme : configTabColorTheme - 1;
    if (themeIndex >= DJUI_THEME_MAX) {
        themeIndex = configDjuiTheme < DJUI_THEME_MAX ? configDjuiTheme : DJUI_THEME_DARK;
    }
    return gDjuiThemes[themeIndex];
}

static struct DjuiTheme* playerlist_get_player_theme(void) {
    if (configTabPlayerColorTheme == 0) {
        return playerlist_get_tab_theme();
    }
    u32 themeIndex = configTabPlayerColorTheme - 1;
    if (themeIndex >= DJUI_THEME_MAX) { themeIndex = configDjuiTheme; }
    return gDjuiThemes[themeIndex];
}

static u32 playerlist_hash_name(const char* value) {
    u32 hash = 2166136261u;
    if (value == NULL) { return hash; }
    while (*value) {
        hash ^= (u8)*value++;
        hash *= 16777619u;
    }
    return hash;
}

static struct DjuiColor playerlist_random_color(const char* key) {
    u32 hash = playerlist_hash_name(key);
    struct DjuiColor color = {
        (u8)(80 + (hash & 0xAF)),
        (u8)(80 + ((hash >> 8) & 0xAF)),
        (u8)(80 + ((hash >> 16) & 0xAF)),
        255
    };
    return color;
}

static void playerlist_colorize_mario_text(char* output, size_t outputSize, const char* input) {
    static const char* colors[4] = {
        "\\#ff3030\\", "\\#40e740\\", "\\#40b0ff\\", "\\#ffef40\\"
    };
    if (outputSize == 0) { return; }
    output[0] = '\0';
    size_t used = 0;
    u32 colorIndex = 0;
    const char* cursor = input ? input : "";
    while (*cursor) {
        char character[10] = { 0 };
        djui_unicode_get_char(cursor, character);
        size_t colorLength = strlen(colors[colorIndex++ % 4]);
        size_t charLength = strlen(character);
        if (used + colorLength + charLength + 1 >= outputSize) { break; }
        memcpy(output + used, colors[(colorIndex - 1) % 4], colorLength);
        used += colorLength;
        memcpy(output + used, character, charLength);
        used += charLength;
        output[used] = '\0';
        cursor = djui_unicode_next_char((char*)cursor);
    }
}

static struct DjuiColor playerlist_get_normal_text_color(const char* key) {
    struct DjuiTheme* theme = playerlist_get_tab_theme();
    if (configTabTextColorMode == 1) {
        return playerlist_random_color(key);
    }
    if (configTabTextColorMode == 3) {
        return (struct DjuiColor){ (u8)configTabTextR, (u8)configTabTextG, (u8)configTabTextB, 255 };
    }
    return theme->interactables.textColor;
}

static void playerlist_set_normal_text(struct DjuiText* text, const char* value) {
    if (text == NULL) { return; }
    if (configTabTextColorMode == 2) {
        char colorized[1024];
        playerlist_colorize_mario_text(colorized, sizeof(colorized), value);
        djui_base_set_color(&text->base, 255, 255, 255, 255);
        djui_text_set_text(text, colorized);
        return;
    }
    struct DjuiColor color = playerlist_get_normal_text_color(value);
    djui_base_set_color(&text->base, color.r, color.g, color.b, color.a);
    djui_text_set_text(text, value ? value : "");
}

static void playerlist_set_player_name(u8 row, struct NetworkPlayer* np, const char* name) {
    char displayName[MAX_CONFIG_STRING + 40];
    if (np == gNetworkPlayerServer && configTabHighlightHost) {
        snprintf(displayName, sizeof(displayName), "%s [HOST]%s", name, np == gNetworkPlayerLocal ? " [VOCÊ]" : "");
    } else if (np == gNetworkPlayerLocal && configTabHighlightLocalPlayer) {
        snprintf(displayName, sizeof(displayName), "%s [VOCÊ]", name);
    } else {
        snprintf(displayName, sizeof(displayName), "%s", name);
    }

    if (configTabPlayerTextColorMode == 3) {
        char colorized[1024];
        playerlist_colorize_mario_text(colorized, sizeof(colorized), displayName);
        djui_base_set_color(&djuiTextNames[row]->base, 255, 255, 255, 255);
        djui_text_set_text(djuiTextNames[row], colorized);
        return;
    }

    struct DjuiColor color;
    switch (configTabPlayerTextColorMode) {
        case 0: {
            u8* rgb = network_get_player_text_color(np->localIndex);
            color = (struct DjuiColor){ rgb[0], rgb[1], rgb[2], 255 };
            break;
        }
        case 1:
            color = playerlist_get_tab_theme()->interactables.textColor;
            break;
        case 2:
            color = playerlist_random_color(np->name);
            break;
        case 4:
            color = (struct DjuiColor){ (u8)configTabPlayerTextR, (u8)configTabPlayerTextG, (u8)configTabPlayerTextB, 255 };
            break;
        default:
            color = playerlist_get_tab_theme()->interactables.textColor;
            break;
    }
    djui_base_set_color(&djuiTextNames[row]->base, color.r, color.g, color.b, color.a);
    djui_text_set_text(djuiTextNames[row], displayName);
}

static const char* playerlist_ping_quality(u32 pingMs) {
    if (pingMs < 100) { return "latência baixa"; }
    if (pingMs < 200) { return "latência moderada"; }
    return "latência alta";
}

static void playerlist_append_status(char* buffer, size_t bufferSize, const char* text) {
    size_t length = strlen(buffer);
    if (length < bufferSize - 1) {
        snprintf(buffer + length, bufferSize - length, "%s", text);
    }
}

static void playerlist_update_status(void) {
    if (djuiTextStatus == NULL) { return; }

    char status[256] = { 0 };
    char part[128] = { 0 };
    if (configTabShowPlayerCount) {
        u32 connected = network_player_connected_count();
        if (gServerSettings.headlessServer && gNetworkPlayerServer != NULL && gNetworkPlayerServer->connected && connected > 0) {
            connected--;
        }
        u32 capacity = gServerSettings.maxPlayers;
        if (capacity == 0 || capacity > MAX_PLAYERS) { capacity = MAX_PLAYERS; }
        if (connected > capacity) { capacity = connected; }
        snprintf(part, sizeof(part), "Jogadores: %u/%u", connected, capacity);
        playerlist_append_status(status, sizeof(status), part);
    }

    if (configTabShowConnectionState) {
        if (status[0] != '\0') { playerlist_append_status(status, sizeof(status), "  |  "); }
        if (gNetworkType == NT_SERVER) {
            playerlist_append_status(status, sizeof(status), "Conectado como host");
        } else if (gNetworkType == NT_CLIENT) {
            playerlist_append_status(status, sizeof(status), "Conectado ao servidor");
            if (gNetworkPlayerServer != NULL && gNetworkPlayerServer->connected) {
                u32 pingMs = gNetworkPlayerServer->ping / 2;
                snprintf(part, sizeof(part), "  |  Ping: %u ms (%s)", pingMs, playerlist_ping_quality(pingMs));
                playerlist_append_status(status, sizeof(status), part);
            }
        } else {
            playerlist_append_status(status, sizeof(status), "Sem conexão");
        }
    }

    playerlist_set_normal_text(djuiTextStatus, status);
    djui_panel_modlist_apply_tab_theme(playerlist_get_tab_theme());
    djui_base_set_visible(&djuiTextStatus->base, status[0] != '\0');
}

static void playerlist_copy_name(struct DjuiBase* caller) {
    s64 rowIndex = caller->tag;
    if (rowIndex < 0 || rowIndex >= MAX_PLAYERS) { return; }
    struct NetworkPlayer* np = sPlayersForRows[rowIndex];
    if (np == NULL || !np->connected) {
        djui_popup_create("Este jogador não está mais conectado.", 2);
        return;
    }
    if (SDL_SetClipboardText(np->name) == 0) {
        djui_popup_create("Nome copiado.", 2);
    } else {
        char error[160] = { 0 };
        snprintf(error, sizeof(error), "Não foi possível copiar o nome: %s", SDL_GetError());
        djui_popup_create(error, 4);
    }
}

static struct TextureInfo sCharacterSelectIcons[MAX_PLAYERS];
static char sCharacterSelectIconStrings[MAX_PLAYERS][16];
static bool sCharacterSelectIconIsString[MAX_PLAYERS] = { false };
static bool sCharacterSelectIconValid[MAX_PLAYERS] = { false };
static bool sCharacterSelectIconQueried[MAX_PLAYERS] = { false };
static struct NetworkPlayer* sCharacterSelectIconPlayers[MAX_PLAYERS] = { NULL };
static u8 sCharacterSelectIconModels[MAX_PLAYERS] = { 0 };
static u8 sCharacterSelectIconOverrideModels[MAX_PLAYERS] = { 0 };
static f32 sCharacterSelectIconRefreshAt[MAX_PLAYERS] = { 0 };

static bool playerlist_get_character_select_icon(u8 row, struct NetworkPlayer* np, struct TextureInfo* output, const char** stringOutput) {
    f32 now = clock_elapsed();
    bool shouldRefresh = !sCharacterSelectIconQueried[row] ||
                         sCharacterSelectIconPlayers[row] != np ||
                         sCharacterSelectIconModels[row] != np->modelIndex ||
                         sCharacterSelectIconOverrideModels[row] != np->overrideModelIndex ||
                         now >= sCharacterSelectIconRefreshAt[row];

    if (shouldRefresh) {
        sCharacterSelectIconQueried[row] = true;
        sCharacterSelectIconPlayers[row] = np;
        sCharacterSelectIconModels[row] = np->modelIndex;
        sCharacterSelectIconOverrideModels[row] = np->overrideModelIndex;
        sCharacterSelectIconRefreshAt[row] = now + 1.0f;
        sCharacterSelectIconValid[row] = false;
        sCharacterSelectIconIsString[row] = false;
        sCharacterSelectIconStrings[row][0] = '\\0';

        lua_State* L = gLuaState;
        if (L != NULL) {
            int stackTop = lua_gettop(L);
            lua_getglobal(L, "charSelect");
            if (lua_istable(L, -1)) {
                lua_getfield(L, -1, "character_get_life_icon");
                if (lua_isfunction(L, -1)) {
                    lua_pushinteger(L, np->localIndex);
                    if (lua_pcall(L, 1, 1, 0) == LUA_OK) {
                        if (lua_isuserdata(L, -1) || lua_istable(L, -1)) {
                            struct TextureInfo* icon = smlua_to_texture_info(L, -1);
                            if (icon != NULL && icon->texture != NULL &&
                                icon->width > 0 && icon->height > 0) {
                                sCharacterSelectIcons[row] = *icon;
                                sCharacterSelectIconValid[row] = true;
                            }
                        } else if (lua_type(L, -1) == LUA_TSTRING) {
                            const char* iconString = lua_tostring(L, -1);
                            if (iconString != NULL && iconString[0] != '\\0') {
                                snprintf(sCharacterSelectIconStrings[row],
                                         sizeof(sCharacterSelectIconStrings[row]), "%s", iconString);
                                sCharacterSelectIconIsString[row] = true;
                            }
                        }
                    }
                }
            }
            lua_settop(L, stackTop);
        }
    }

    if (sCharacterSelectIconIsString[row]) {
        *stringOutput = sCharacterSelectIconStrings[row];
        return true;
    }
    if (!sCharacterSelectIconValid[row]) { return false; }
    *output = sCharacterSelectIcons[row];
    *stringOutput = NULL;
    return true;
}

static void playerlist_update_icon(u8 row, struct NetworkPlayer* np, u8 charIndex) {
    struct TextureInfo iconInfo = gCharacters[charIndex].hudHeadTexture;
    struct TextureInfo customIcon;
    const char* iconString = NULL;
    bool hasCustomIcon = playerlist_get_character_select_icon(row, np, &customIcon, &iconString);

    if (hasCustomIcon && iconString != NULL) {
        djui_base_set_visible(&djuiHeadIconImages[row]->base, false);
        djui_base_set_visible(&djuiHeadIconTexts[row]->base, true);
        djui_text_set_text(djuiHeadIconTexts[row], iconString);
        djui_text_set_font(djuiHeadIconTexts[row], gDjuiFonts[5]);

        const u8* shirtColor = np->overridePalette.parts[SHIRT];
        djui_base_set_color(&djuiHeadIconTexts[row]->base,
                            shirtColor[0], shirtColor[1], shirtColor[2], 255);
        return;
    }

    if (hasCustomIcon) {
        iconInfo = customIcon;
    }
    djui_base_set_visible(&djuiHeadIconImages[row]->base, true);
    djui_base_set_visible(&djuiHeadIconTexts[row]->base, false);
    djuiHeadIconImages[row]->textureInfo = iconInfo;
}

static void playerlist_update_row(u8 i, struct NetworkPlayer* np) {
    u8 charIndex = np->overrideModelIndex;
    char sActNum[16];
    char sPingValue[24];
    if (np->currActNum != 99 && np->currActNum != 0) {
        snprintf(sActNum, sizeof(sActNum), "# %d", np->currActNum);
    } else if (np->currActNum == 0) {
        snprintf(sActNum, sizeof(sActNum), " ");
    } else {
        snprintf(sActNum, sizeof(sActNum), "Done");
    }

    if (charIndex >= CT_MAX) { charIndex = 0; }
    playerlist_update_icon(i, np, charIndex);

    s16 pingValue = np->ping / 150;
    switch (pingValue) {
        case 0:  djuiPingImages[i]->textureInfo.texture = texture_ping_full;  break;
        case 1:  djuiPingImages[i]->textureInfo.texture = texture_ping_four;  break;
        case 2:  djuiPingImages[i]->textureInfo.texture = texture_ping_three; break;
        case 3:  djuiPingImages[i]->textureInfo.texture = texture_ping_two;   break;
        case 4:  djuiPingImages[i]->textureInfo.texture = texture_ping_one;   break;
        default: djuiPingImages[i]->textureInfo.texture = texture_ping_empty; break;
    }

    bool hiddenServer = (np == gNetworkPlayerServer && gServerSettings.headlessServer);
    bool inPage = sPlayer >= sPlayerListSize * sPageIndex && sPlayer < sPlayerListSize * (sPageIndex + 1);
    if (!hiddenServer) { sPlayer++; }

    sPlayersForRows[i] = np;
    djui_base_set_visible(&djuiRow[i]->base, np->connected && !hiddenServer && inPage);
    djui_base_set_visible(&djuiPingImages[i]->base, configShowPing);
    djui_base_set_visible(&djuiTextPingValues[i]->base, configTabShowNumericPing);
    djui_base_set_visible(&djuiCopyButtons[i]->base, configTabShowCopyButton);
    djui_base_set_visible(&djuiTextDescriptions[i]->base, configTabShowDescription && configTabStyle != 1);
    djui_base_set_visible(&djuiTextLocations[i]->base, configTabShowLocation && configTabStyle != 1);
    djui_base_set_visible(&djuiTextAct[i]->base, configTabShowAct && configTabStyle != 1);

    struct DjuiTheme* tabTheme = playerlist_get_tab_theme();
    struct DjuiTheme* playerTheme = playerlist_get_player_theme();
    bool isHost = configTabHighlightHost && np == gNetworkPlayerServer;
    bool isLocal = configTabHighlightLocalPlayer && np == gNetworkPlayerLocal;
    struct DjuiColor rowColor = playerTheme->interactables.defaultRectColor;
    if (configTabStyle == 2) {
        rowColor = isLocal ? playerTheme->interactables.hoveredRectColor : playerTheme->interactables.cursorDownRectColor;
    } else if (isLocal) {
        rowColor = playerTheme->interactables.hoveredRectColor;
    } else if (isHost) {
        rowColor = playerTheme->interactables.cursorDownRectColor;
    }
    u8 alpha = configTabStyle == 2 ? 210 : ((isHost || isLocal) ? 150 : 90);
    djui_base_set_color(&djuiRow[i]->base, rowColor.r, rowColor.g, rowColor.b, alpha);
    bool emphasized = configTabStyle == 2 || isHost || isLocal;
    djui_base_set_border_width(&djuiRow[i]->base, emphasized ? (configTabStyle == 2 ? 2.0f : 1.5f) : 0.0f);
    struct DjuiColor borderColor = isHost ? playerTheme->threePanels.borderColor : playerTheme->interactables.hoveredBorderColor;
    djui_base_set_border_color(&djuiRow[i]->base, borderColor.r, borderColor.g, borderColor.b, 255);

    playerlist_set_player_name(i, np, np->name);
    if (configTabTextColorMode == 2) {
        char colorizedDescription[1024];
        playerlist_colorize_mario_text(colorizedDescription, sizeof(colorizedDescription), np->description);
        djui_base_set_color(&djuiTextDescriptions[i]->base, 255, 255, 255, 255);
        djui_text_set_text(djuiTextDescriptions[i], colorizedDescription);
    } else {
        playerlist_set_normal_text(djuiTextDescriptions[i], np->description);
    }

    const char* location = np->overrideLocation[0] == '\0'
        ? get_level_name(np->currCourseNum, np->currLevelNum, np->currAreaIndex)
        : np->overrideLocation;
    playerlist_set_normal_text(djuiTextLocations[i], location);
    playerlist_set_normal_text(djuiTextAct[i], sActNum);

    if (np == gNetworkPlayerLocal) {
        snprintf(sPingValue, sizeof(sPingValue), "Local");
    } else {
        snprintf(sPingValue, sizeof(sPingValue), "%u ms", np->ping / 2);
    }
    playerlist_set_normal_text(djuiTextPingValues[i], sPingValue);
    (void)tabTheme;
}

static void playerlist_apply_layout(void) {
    if (gDjuiPlayerList == NULL) { return; }
    sPlayerListSize = configTabStyle == 2 ? 8 : 16;
    sPlayerRowHeight = configTabStyle == 1 ? 24.0f : (configTabStyle == 2 ? 48.0f : 32.0f);
    f32 bodyHeight = 24 + (sPlayerListSize * sPlayerRowHeight) + (sPlayerListSize - 1) * 4;
    djui_three_panel_set_body_size(gDjuiPlayerList, bodyHeight);
    djui_base_set_size(&gDjuiPlayerList->base, 710, bodyHeight + (32 + 16) + 32 + 32);

    f32 pingWidth = configTabStyle == 2 ? 32.0f : sPlayerRowHeight;
    f32 headSize = configTabStyle == 2 ? 40.0f : sPlayerRowHeight;
    f32 nameWidth = configTabStyle == 2 ? 150.0f : (configTabStyle == 1 ? 260.0f : 130.0f);
    f32 descWidth = configTabStyle == 2 ? 90.0f : 85.0f;
    f32 locationWidth = configTabStyle == 2 ? 120.0f : 145.0f;
    f32 actWidth = configTabStyle == 2 ? 40.0f : 50.0f;
    f32 pingTextWidth = configTabStyle == 2 ? 50.0f : 55.0f;
    f32 copyWidth = configTabStyle == 2 ? 60.0f : 70.0f;

    for (u8 i = 0; i < MAX_PLAYERS; i++) {
        djui_base_set_size(&djuiRow[i]->base, 1.0f, sPlayerRowHeight);
        djui_flow_layout_set_margin(djuiRow[i], configTabStyle == 2 ? 7 : 4);
        djui_base_set_size(&djuiPingImages[i]->base, pingWidth, sPlayerRowHeight);
        djui_base_set_size(&djuiHeadIconImages[i]->base, headSize, headSize);
        djui_base_set_size(&djuiHeadIconTexts[i]->base, headSize, headSize);
        djui_base_set_size(&djuiTextNames[i]->base, nameWidth, sPlayerRowHeight);
        djui_base_set_size(&djuiTextDescriptions[i]->base, descWidth, sPlayerRowHeight);
        djui_base_set_size(&djuiTextLocations[i]->base, locationWidth, sPlayerRowHeight);
        djui_base_set_size(&djuiTextAct[i]->base, actWidth, sPlayerRowHeight);
        djui_base_set_size(&djuiTextPingValues[i]->base, pingTextWidth, sPlayerRowHeight);
        djui_base_set_size(&djuiCopyButtons[i]->base, copyWidth, sPlayerRowHeight);
    }

    sPlayerListStyleApplied = configTabStyle;
    u8 pages = djui_panel_playerlist_get_page_count();
    if (sPageIndex >= pages) { sPageIndex = 0; }
}

void djui_panel_playerlist_on_render_pre(UNUSED struct DjuiBase* base, UNUSED bool* skipRender) {
    if (gDjuiInMainMenu || gNetworkType == NT_NONE) {
        if (gDjuiPlayerList != NULL) { djui_base_set_visible(&gDjuiPlayerList->base, false); }
        if (gDjuiModList != NULL) { djui_base_set_visible(&gDjuiModList->base, false); }
        return;
    }

    if (sPlayerListStyleApplied != configTabStyle) { playerlist_apply_layout(); }
    playerlist_update_status();
    s32 j = 0;
    sPlayer = 0;
    for (s32 i = 0; i < MAX_PLAYERS; i++) {
        struct NetworkPlayer* np = &gNetworkPlayers[i];
        if (!np->connected) { continue; }
        if (np == gNetworkPlayerServer && gServerSettings.headlessServer) {
            sPlayersForRows[j] = NULL;
            continue;
        }
        playerlist_update_row(j++, np);
    }
    while (j < MAX_PLAYERS) {
        djui_base_set_visible(&djuiRow[j]->base, false);
        sPlayersForRows[j] = NULL;
        j++;
    }
}

u8 djui_panel_playerlist_get_page_count(void) {
    u32 connected = network_player_connected_count();
    if (gServerSettings.headlessServer && gNetworkPlayerServer != NULL && gNetworkPlayerServer->connected && connected > 0) { connected--; }
    if (sPlayerListSize == 0) { return 1; }
    u32 pages = (connected + sPlayerListSize - 1) / sPlayerListSize;
    return (u8)MAX(1, MIN(pages, 255));
}

void djui_panel_playerlist_create(UNUSED struct DjuiBase* caller) {
    if (gDjuiPlayerList != NULL) {
        djui_base_destroy(&gDjuiPlayerList->base);
        gDjuiPlayerList = NULL;
    }

    sPlayerListSize = configTabStyle == 2 ? 8 : 16;
    sPlayerRowHeight = configTabStyle == 1 ? 24.0f : (configTabStyle == 2 ? 48.0f : 32.0f);
    sPlayerListStyleApplied = configTabStyle;
    sPageIndex = 0;
    f32 bodyHeight = 24 + (sPlayerListSize * sPlayerRowHeight) + (sPlayerListSize - 1) * 4;
    struct DjuiThreePanel* panel = djui_panel_menu_create_coopdx(DLANG(PLAYER_LIST, PLAYERS), false);
    djui_three_panel_set_body_size(panel, bodyHeight);
    gDjuiPlayerList = panel;
    panel->base.on_render_pre = djui_panel_playerlist_on_render_pre;
    djui_base_set_alignment(&panel->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_base_set_size_type(&panel->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&panel->base, 710, bodyHeight + (32 + 16) + 32 + 32);
    struct DjuiTheme* tabTheme = playerlist_get_tab_theme();
    djui_base_set_color(&panel->base, tabTheme->threePanels.rectColor.r, tabTheme->threePanels.rectColor.g,
        tabTheme->threePanels.rectColor.b, tabTheme->threePanels.rectColor.a);
    djui_base_set_border_color(&panel->base, tabTheme->threePanels.borderColor.r, tabTheme->threePanels.borderColor.g,
        tabTheme->threePanels.borderColor.b, tabTheme->threePanels.borderColor.a);
    djui_base_set_visible(&panel->base, false);

    struct DjuiBase* body = djui_three_panel_get_body(panel);
    djui_flow_layout_set_margin((struct DjuiFlowLayout*)body, 4);
    djuiTextStatus = djui_text_create(body, "");
    djui_base_set_size_type(&djuiTextStatus->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&djuiTextStatus->base, 1.0f, 24.0f);
    djui_text_set_alignment(djuiTextStatus, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);

    for (u8 i = 0; i < MAX_PLAYERS; i++) {
        struct DjuiFlowLayout* row = djui_flow_layout_create(body);
        djui_base_set_size_type(&row->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&row->base, 1.0f, sPlayerRowHeight);
        djui_flow_layout_set_flow_direction(row, DJUI_FLOW_DIR_RIGHT);
        djui_flow_layout_set_margin(row, configTabStyle == 2 ? 7 : 4);
        djui_base_set_visible(&row->base, false);
        djuiRow[i] = row;

        struct DjuiImage* pingImage = djui_image_create(&row->base, texture_ping_empty, 16, 16, G_IM_FMT_RGBA, G_IM_SIZ_16b);
        djui_base_set_size(&pingImage->base, configTabStyle == 2 ? 32.0f : sPlayerRowHeight, sPlayerRowHeight);
        djuiPingImages[i] = pingImage;

        struct DjuiImage* headImage = djui_image_create(&row->base, texture_hud_char_mario_head, 16, 16, G_IM_FMT_RGBA, G_IM_SIZ_16b);
        f32 headSize = configTabStyle == 2 ? 40.0f : (configTabStyle == 1 ? 24.0f : 32.0f);
        djui_base_set_size(&headImage->base, headSize, headSize);
        djuiHeadIconImages[i] = headImage;

        struct DjuiText* headText = djui_text_create(&row->base, "?");
        djui_base_set_size_type(&headText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&headText->base, headSize, headSize);
        djui_text_set_alignment(headText, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
        djui_text_set_font(headText, gDjuiFonts[5]);
        djui_text_set_font_scale(headText, gDjuiFonts[5]->defaultFontScale);
        djui_base_set_color(&headText->base, 255, 255, 255, 255);
        djui_base_set_visible(&headText->base, false);
        djuiHeadIconTexts[i] = headText;

        struct DjuiText* nameText = djui_text_create(&row->base, DLANG(PLAYER_LIST, NAME));
        djui_base_set_size_type(&nameText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&nameText->base, configTabStyle == 2 ? 150 : (configTabStyle == 1 ? 260 : 130), sPlayerRowHeight);
        djuiTextNames[i] = nameText;

        struct DjuiText* descriptionText = djui_text_create(&row->base, "");
        djui_base_set_size_type(&descriptionText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&descriptionText->base, configTabStyle == 2 ? 90 : 85, sPlayerRowHeight);
        djui_text_set_alignment(descriptionText, DJUI_HALIGN_CENTER, DJUI_VALIGN_TOP);
        djuiTextDescriptions[i] = descriptionText;

        struct DjuiText* locationText = djui_text_create(&row->base, DLANG(PLAYER_LIST, LOCATION));
        djui_base_set_size_type(&locationText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&locationText->base, configTabStyle == 2 ? 120 : 145, sPlayerRowHeight);
        djui_text_set_alignment(locationText, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
        djuiTextLocations[i] = locationText;

        struct DjuiText* actText = djui_text_create(&row->base, DLANG(PLAYER_LIST, ACT));
        djui_base_set_size_type(&actText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&actText->base, configTabStyle == 2 ? 40 : 50, sPlayerRowHeight);
        djui_text_set_alignment(actText, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
        djuiTextAct[i] = actText;

        struct DjuiText* pingText = djui_text_create(&row->base, "");
        djui_base_set_size_type(&pingText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&pingText->base, configTabStyle == 2 ? 50 : 55, sPlayerRowHeight);
        djui_text_set_alignment(pingText, DJUI_HALIGN_CENTER, DJUI_VALIGN_TOP);
        djuiTextPingValues[i] = pingText;

        struct DjuiButton* copyButton = djui_button_create(&row->base, "Copiar", DJUI_BUTTON_STYLE_NORMAL, playerlist_copy_name);
        djui_base_set_size_type(&copyButton->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&copyButton->base, configTabStyle == 2 ? 60 : 70, sPlayerRowHeight);
        copyButton->base.tag = i;
        djuiCopyButtons[i] = copyButton;
    }
}
