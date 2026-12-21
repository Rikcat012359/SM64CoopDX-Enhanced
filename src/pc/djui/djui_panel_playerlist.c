#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>

#include "djui.h"
#include "djui_panel_menu.h"
#include "djui_panel_playerlist.h"
#include "djui_panel_modlist.h"
#include "djui_theme.h"
#include "game/level_info.h"
#include "game/mario_misc.h"
#include "pc/configfile.h"
#include "pc/network/network.h"
#include "pc/network/network_player.h"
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
static struct DjuiImage* djuiPingImages[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextNames[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextDescriptions[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextLocations[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextAct[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextPingValues[MAX_PLAYERS] = { 0 };
static struct DjuiButton* djuiCopyButtons[MAX_PLAYERS] = { 0 };
static struct NetworkPlayer* sPlayersForRows[MAX_PLAYERS] = { 0 };
static struct DjuiText* djuiTextStatus = NULL;

const u8 sPlayerListSize = 16;
u8 sPageIndex = 0;
static u8 sPlayer = 0; // all player slots always exist; this switches their visibility on and off if they're connected or not

static struct DjuiTheme* playerlist_get_theme(void) {
    u32 themeIndex = configTabColorTheme == 0 ? configDjuiTheme : configTabColorTheme - 1;
    if (themeIndex >= DJUI_THEME_MAX) {
        themeIndex = configDjuiTheme < DJUI_THEME_MAX ? configDjuiTheme : DJUI_THEME_DARK;
    }
    return gDjuiThemes[themeIndex];
}

static void playerlist_append_status(char* buffer, size_t bufferSize, const char* text) {
    size_t length = strlen(buffer);
    if (length < bufferSize - 1) {
        snprintf(buffer + length, bufferSize - length, "%s", text);
    }
}

static const char* playerlist_ping_quality(u32 pingMs) {
    // These are descriptive latency bands only; no packet-loss metric is available here.
    if (pingMs < 100) { return "latência baixa"; }
    if (pingMs < 200) { return "latência moderada"; }
    return "latência alta";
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

    struct DjuiTheme* theme = playerlist_get_theme();
    djui_base_set_color(&djuiTextStatus->base,
        theme->interactables.textColor.r,
        theme->interactables.textColor.g,
        theme->interactables.textColor.b,
        255);
    djui_text_set_text(djuiTextStatus, status);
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

static void playerlist_update_row(u8 i, struct NetworkPlayer* np) {
    u8 charIndex = np->overrideModelIndex;
    char sActNum[16];
    char sPingValue[24];
    char sPlayerName[MAX_CONFIG_STRING + 32];

    if (np->currActNum != 99 && np->currActNum != 0) {
        snprintf(sActNum, sizeof(sActNum), "# %d", np->currActNum);
    } else if (np->currActNum == 0) {
        snprintf(sActNum, sizeof(sActNum), " ");
    } else {
        snprintf(sActNum, sizeof(sActNum), "Done");
    }

    if (charIndex >= CT_MAX) { charIndex = 0; }
    djuiHeadIconImages[i]->textureInfo.texture = gCharacters[charIndex].hudHeadTexture.texture;

    s16 pingValue = np->ping / 150;
    switch (pingValue) {
        case 0:  djuiPingImages[i]->textureInfo.texture = texture_ping_full;  break;
        case 1:  djuiPingImages[i]->textureInfo.texture = texture_ping_four;  break;
        case 2:  djuiPingImages[i]->textureInfo.texture = texture_ping_three; break;
        case 3:  djuiPingImages[i]->textureInfo.texture = texture_ping_two;   break;
        case 4:  djuiPingImages[i]->textureInfo.texture = texture_ping_one;   break;
        default: djuiPingImages[i]->textureInfo.texture = texture_ping_empty; break;
    }

    u8 visible = np->connected;
    if (np == gNetworkPlayerServer && gServerSettings.headlessServer) {
        visible = false;
    } else if (sPlayer < sPlayerListSize * sPageIndex) {
        visible = false;
        sPlayer++;
    }

    sPlayersForRows[i] = np;
    djui_base_set_visible(&djuiRow[i]->base, visible);
    djui_base_set_visible(&djuiPingImages[i]->base, configShowPing);
    djui_base_set_visible(&djuiTextPingValues[i]->base, configTabShowNumericPing);
    djui_base_set_visible(&djuiCopyButtons[i]->base, configTabShowCopyButton);
    djui_base_set_visible(&djuiTextDescriptions[i]->base, configTabShowDescription);
    djui_base_set_visible(&djuiTextLocations[i]->base, configTabShowLocation);
    djui_base_set_visible(&djuiTextAct[i]->base, configTabShowAct);

    struct DjuiTheme* theme = playerlist_get_theme();
    bool isHost = configTabHighlightHost && np == gNetworkPlayerServer;
    bool isLocal = configTabHighlightLocalPlayer && np == gNetworkPlayerLocal;
    struct DjuiColor rowColor = theme->interactables.defaultRectColor;
    if (isLocal) {
        rowColor = theme->interactables.hoveredRectColor;
    } else if (isHost) {
        rowColor = theme->interactables.cursorDownRectColor;
    }
    djui_base_set_color(&djuiRow[i]->base, rowColor.r, rowColor.g, rowColor.b, isHost || isLocal ? 150 : 90);
    djui_base_set_border_width(&djuiRow[i]->base, isHost || isLocal ? 2.0f : 0.0f);
    struct DjuiColor borderColor = isHost ? theme->threePanels.borderColor : theme->interactables.hoveredBorderColor;
    djui_base_set_border_color(&djuiRow[i]->base, borderColor.r, borderColor.g, borderColor.b, 255);

    if (configTabColorizeIcons) {
        enum PlayerPart part = SHIRT;
        if (configTabIconColorPart == 1) { part = PANTS; }
        else if (configTabIconColorPart == 2) { part = CAP; }
        u8 r = network_player_get_override_palette_color_channel(np, part, 0);
        u8 g = network_player_get_override_palette_color_channel(np, part, 1);
        u8 b = network_player_get_override_palette_color_channel(np, part, 2);
        djui_base_set_color(&djuiHeadIconImages[i]->base, r, g, b, 255);
    } else {
        djui_base_set_color(&djuiHeadIconImages[i]->base, 255, 255, 255, 255);
    }

    u8* rgb = network_get_player_text_color(np->localIndex);
    if (np == gNetworkPlayerServer && configTabHighlightHost) {
        snprintf(sPlayerName, sizeof(sPlayerName), "%s [HOST]%s", np->name,
            np == gNetworkPlayerLocal ? " [VOCÊ]" : "");
    } else if (np == gNetworkPlayerLocal && configTabHighlightLocalPlayer) {
        snprintf(sPlayerName, sizeof(sPlayerName), "%s [VOCÊ]", np->name);
    } else {
        snprintf(sPlayerName, sizeof(sPlayerName), "%s", np->name);
    }
    djui_base_set_color(&djuiTextNames[i]->base, rgb[0], rgb[1], rgb[2], 255);
    djui_text_set_text(djuiTextNames[i], sPlayerName);

    djui_base_set_color(&djuiTextDescriptions[i]->base, np->descriptionR, np->descriptionG, np->descriptionB, np->descriptionA);
    djui_text_set_text(djuiTextDescriptions[i], np->description);

    djui_base_set_color(&djuiTextLocations[i]->base,
        theme->interactables.textColor.r, theme->interactables.textColor.g, theme->interactables.textColor.b, 255);
    djui_text_set_text(djuiTextLocations[i],
        np->overrideLocation[0] == '\0'
          ? get_level_name(np->currCourseNum, np->currLevelNum, np->currAreaIndex)
          : np->overrideLocation
    );

    djui_base_set_color(&djuiTextAct[i]->base,
        theme->interactables.textColor.r, theme->interactables.textColor.g, theme->interactables.textColor.b, 255);
    djui_text_set_text(djuiTextAct[i], sActNum);

    if (np == gNetworkPlayerLocal) {
        snprintf(sPingValue, sizeof(sPingValue), "Local");
    } else {
        // The existing network diagnostics log reports np->ping / 2 as milliseconds.
        snprintf(sPingValue, sizeof(sPingValue), "%u ms", np->ping / 2);
    }
    djui_base_set_color(&djuiTextPingValues[i]->base,
        theme->interactables.textColor.r, theme->interactables.textColor.g, theme->interactables.textColor.b, 255);
    djui_text_set_text(djuiTextPingValues[i], sPingValue);
}

void djui_panel_playerlist_on_render_pre(UNUSED struct DjuiBase* base, UNUSED bool* skipRender) {
    if (gDjuiInMainMenu || gNetworkType == NT_NONE) {
        if (gDjuiPlayerList != NULL) {
            djui_base_set_visible(&gDjuiPlayerList->base, false);
        }
        if (gDjuiModList != NULL) {
            djui_base_set_visible(&gDjuiModList->base, false);
        }
        return;
    }

    playerlist_update_status();
    s32 j = 0;
    sPlayer = 0;

    for (s32 i = 0; i < MAX_PLAYERS; i++) {
        struct NetworkPlayer* np = &gNetworkPlayers[i];
        if (!np->connected) { continue; }
        playerlist_update_row(j++, np);
    }

    while (j < MAX_PLAYERS) {
        djui_base_set_visible(&djuiRow[j]->base, false);
        sPlayersForRows[j] = NULL;
        j++;
    }
}

void djui_panel_playerlist_create(UNUSED struct DjuiBase* caller) {
    f32 bodyHeight = 24 + (sPlayerListSize * 32) + (sPlayerListSize - 1) * 4;

    if (gDjuiPlayerList != NULL) {
        djui_base_destroy(&gDjuiPlayerList->base);
        gDjuiPlayerList = NULL;
    }

    struct DjuiThreePanel* panel = djui_panel_menu_create(DLANG(PLAYER_LIST, PLAYERS), false);
    djui_three_panel_set_body_size(panel, bodyHeight);
    gDjuiPlayerList = panel;
    panel->base.on_render_pre = djui_panel_playerlist_on_render_pre;
    djui_base_set_alignment(&panel->base, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_base_set_size_type(&panel->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&panel->base, 710, bodyHeight + (32 + 16) + 32 + 32);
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
        djui_base_set_size(&row->base, 1.0f, 32.0f);
        djui_flow_layout_set_flow_direction(row, DJUI_FLOW_DIR_RIGHT);
        djui_flow_layout_set_margin(row, 4);
        djui_base_set_visible(&row->base, false);
        djuiRow[i] = row;

        struct DjuiImage* pingImage = djui_image_create(&row->base, texture_ping_empty, 16, 16, G_IM_FMT_RGBA, G_IM_SIZ_16b);
        djui_base_set_size(&pingImage->base, 32, 32);
        djuiPingImages[i] = pingImage;

        struct DjuiImage* headImage = djui_image_create(&row->base, texture_hud_char_mario_head, 16, 16, G_IM_FMT_RGBA, G_IM_SIZ_16b);
        djui_base_set_size(&headImage->base, 32, 32);
        djuiHeadIconImages[i] = headImage;

        struct DjuiText* nameText = djui_text_create(&row->base, DLANG(PLAYER_LIST, NAME));
        djui_base_set_size_type(&nameText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&nameText->base, 130, 32.0f);
        djuiTextNames[i] = nameText;

        struct DjuiText* descriptionText = djui_text_create(&row->base, "");
        djui_base_set_size_type(&descriptionText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&descriptionText->base, 85, 32.0f);
        djui_text_set_alignment(descriptionText, DJUI_HALIGN_CENTER, DJUI_VALIGN_TOP);
        djuiTextDescriptions[i] = descriptionText;

        struct DjuiText* locationText = djui_text_create(&row->base, DLANG(PLAYER_LIST, LOCATION));
        djui_base_set_size_type(&locationText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&locationText->base, 145, 32.0f);
        djui_text_set_alignment(locationText, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
        djuiTextLocations[i] = locationText;

        struct DjuiText* actText = djui_text_create(&row->base, DLANG(PLAYER_LIST, ACT));
        djui_base_set_size_type(&actText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&actText->base, 50, 32.0f);
        djui_text_set_alignment(actText, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
        djuiTextAct[i] = actText;

        struct DjuiText* pingText = djui_text_create(&row->base, "");
        djui_base_set_size_type(&pingText->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&pingText->base, 55, 32.0f);
        djui_text_set_alignment(pingText, DJUI_HALIGN_CENTER, DJUI_VALIGN_TOP);
        djuiTextPingValues[i] = pingText;

        struct DjuiButton* copyButton = djui_button_create(&row->base, "Copiar", DJUI_BUTTON_STYLE_NORMAL, playerlist_copy_name);
        djui_base_set_size_type(&copyButton->base, DJUI_SVT_ABSOLUTE, DJUI_SVT_ABSOLUTE);
        djui_base_set_size(&copyButton->base, 70, 32);
        copyButton->base.tag = i;
        djuiCopyButtons[i] = copyButton;
    }
}
