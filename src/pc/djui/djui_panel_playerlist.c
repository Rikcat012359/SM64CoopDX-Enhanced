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
#include "sm64.h"
#include "game/characters.h"
#include "mario_geo_switch_case_ids.h"

extern ALIGNED8 const u8 texture_hud_char_mario_head[];
extern struct MarioState gMarioStates[MAX_PLAYERS];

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


#define PLAYERLIST_HEAD_ORDER_MAX 16
#define PLAYERLIST_HEAD_FEATURE (-1)
#define PLAYERLIST_HEAD_NONE (-2)
#define PLAYERLIST_HEAD_ATLAS_WIDTH 128
#define PLAYERLIST_HEAD_ATLAS_HEIGHT 16
#define PLAYERLIST_HEAD_TILE_SIZE 16
#define PLAYERLIST_HEAD_COLOR_TOLERANCE 160

struct PlayerlistHeadIconData {
    struct TextureInfo atlas;
    struct TextureInfo fallbackTexture;
    s16 order[PLAYERLIST_HEAD_ORDER_MAX];
    s16 orderCapless[PLAYERLIST_HEAD_ORDER_MAX];
    u8 orderCount;
    u8 orderCaplessCount;
    u16 headWidth;
    u16 headHeight;
    s16 metalSheetX;
    s16 metalCaplessSheetX;
    bool layered;
    bool fallbackTextureValid;
    bool fallbackStringValid;
    char fallbackString[16];
    struct DjuiColor fallbackColor;
    bool queried;
    struct NetworkPlayer* player;
    u8 modelIndex;
    u8 overrideModelIndex;
    f32 refreshAt;
};

static struct PlayerlistHeadIconData sHeadIcons[MAX_PLAYERS];
static ALIGNED8 Texture sDefaultHeadAtlases[CT_MAX][PLAYERLIST_HEAD_ATLAS_WIDTH * PLAYERLIST_HEAD_ATLAS_HEIGHT * 2];
static struct TextureInfo sDefaultHeadAtlasInfo[CT_MAX];
static bool sDefaultHeadAtlasReady[CT_MAX] = { false };
static struct TextureInfo sWingHudTexture;
static f32 sWingHudRetryAt = 0.0f;

static const struct PlayerPalette* playerlist_get_default_head_palette(u8 characterType) {
    if (characterType >= CT_MAX) { return NULL; }
    for (u16 i = 0; i < gPresetPaletteCount; i++) {
        if (strcmp(gPresetPalettes[i].name, gCharacters[characterType].name) == 0) {
            return &gPresetPalettes[i].palette;
        }
    }
    return characterType == CT_MARIO ? &DEFAULT_MARIO_PALETTE : NULL;
}

static u16 playerlist_read_rgba16_pixel(const Texture* texture, u32 width, u32 x, u32 y) {
    const u8* bytes = (const u8*)texture;
    size_t offset = ((size_t)y * width + x) * 2;
    return (u16)(((u16)bytes[offset] << 8) | bytes[offset + 1]);
}

static void playerlist_write_head_atlas_pixel(Texture* atlas, u32 tile, u32 x, u32 y, u16 pixel) {
    size_t pixelIndex = (size_t)y * PLAYERLIST_HEAD_ATLAS_WIDTH + tile * PLAYERLIST_HEAD_TILE_SIZE + x;
    size_t offset = pixelIndex * 2;
    atlas[offset] = (u8)(pixel >> 8);
    atlas[offset + 1] = (u8)(pixel & 0xFF);
}

static u16 playerlist_head_grayscale_pixel(u16 pixel) {
    u32 red = (pixel >> 11) & 0x1F;
    u32 green = (pixel >> 6) & 0x1F;
    u32 blue = (pixel >> 1) & 0x1F;
    u32 gray = (red * 3 + green * 6 + blue) / 10;
    return (u16)((gray << 11) | (gray << 6) | (gray << 1) | (pixel & 1));
}

static s16 playerlist_match_head_palette_part(u16 pixel, const struct PlayerPalette* palette, bool toad) {
    if ((pixel & 1) == 0 || palette == NULL) { return PLAYERLIST_HEAD_FEATURE; }

    s32 red = (pixel >> 11) & 0x1F;
    s32 green = (pixel >> 6) & 0x1F;
    s32 blue = (pixel >> 1) & 0x1F;
    const enum PlayerPart parts[] = { SKIN, HAIR, CAP, GLOVES };
    s32 bestDistance = INT_MAX;
    s16 bestPart = PLAYERLIST_HEAD_FEATURE;

    for (u32 i = 0; i < sizeof(parts) / sizeof(parts[0]); i++) {
        enum PlayerPart part = parts[i];
        if (part == GLOVES && !toad) { continue; }
        s32 targetRed = palette->parts[part][0] >> 3;
        s32 targetGreen = palette->parts[part][1] >> 3;
        s32 targetBlue = palette->parts[part][2] >> 3;
        s32 dr = red - targetRed;
        s32 dg = green - targetGreen;
        s32 db = blue - targetBlue;
        s32 distance = dr * dr + dg * dg + db * db;
        if (distance < bestDistance) {
            bestDistance = distance;
            bestPart = (s16)part;
        }
    }

    return bestDistance <= PLAYERLIST_HEAD_COLOR_TOLERANCE ? bestPart : PLAYERLIST_HEAD_FEATURE;
}

static bool playerlist_build_default_head_atlas(u8 characterType) {
    if (characterType >= CT_MAX) { return false; }
    if (sDefaultHeadAtlasReady[characterType]) { return true; }

    const struct TextureInfo* source = &gCharacters[characterType].hudHeadTexture;
    const struct PlayerPalette* palette = playerlist_get_default_head_palette(characterType);
    if (source->texture == NULL || source->width != PLAYERLIST_HEAD_TILE_SIZE ||
        source->height != PLAYERLIST_HEAD_TILE_SIZE || source->format != G_IM_FMT_RGBA ||
        source->size != G_IM_SIZ_16b || palette == NULL) {
        return false;
    }

    Texture* atlas = sDefaultHeadAtlases[characterType];
    memset(atlas, 0, PLAYERLIST_HEAD_ATLAS_WIDTH * PLAYERLIST_HEAD_ATLAS_HEIGHT * 2);

    bool isToad = characterType == CT_TOAD;
    for (u32 y = 0; y < PLAYERLIST_HEAD_TILE_SIZE; y++) {
        for (u32 x = 0; x < PLAYERLIST_HEAD_TILE_SIZE; x++) {
            u16 sourcePixel = playerlist_read_rgba16_pixel(source->texture, source->width, x, y);
            if ((sourcePixel & 1) == 0) { continue; }

            s16 part = playerlist_match_head_palette_part(sourcePixel, palette, isToad);
            u16 shadedPixel = playerlist_head_grayscale_pixel(sourcePixel);

            if (part == SKIN) {
                playerlist_write_head_atlas_pixel(atlas, 0, x, y, shadedPixel);
            } else if (part == HAIR) {
                playerlist_write_head_atlas_pixel(atlas, 1, x, y, shadedPixel);
                playerlist_write_head_atlas_pixel(atlas, 6, x, y, shadedPixel);
            } else if (part == CAP) {
                playerlist_write_head_atlas_pixel(atlas, 2, x, y, shadedPixel);
            } else if (part == GLOVES) {
                playerlist_write_head_atlas_pixel(atlas, 1, x, y, shadedPixel);
            } else {
                playerlist_write_head_atlas_pixel(atlas, 3, x, y, sourcePixel);
            }

            playerlist_write_head_atlas_pixel(atlas, 5, x, y, shadedPixel);
            if (part != CAP) {
                playerlist_write_head_atlas_pixel(atlas, 7, x, y, shadedPixel);
            }
        }
    }

    sDefaultHeadAtlasInfo[characterType].texture = atlas;
    sDefaultHeadAtlasInfo[characterType].width = PLAYERLIST_HEAD_ATLAS_WIDTH;
    sDefaultHeadAtlasInfo[characterType].height = PLAYERLIST_HEAD_ATLAS_HEIGHT;
    sDefaultHeadAtlasInfo[characterType].format = G_IM_FMT_RGBA;
    sDefaultHeadAtlasInfo[characterType].size = G_IM_SIZ_16b;
    sDefaultHeadAtlasInfo[characterType].name = "enhanced_generated_head_layers";
    sDefaultHeadAtlasReady[characterType] = true;
    return true;
}

static void playerlist_set_default_head_data(struct PlayerlistHeadIconData* data, u8 characterType) {
    memset(data, 0, sizeof(*data));
    data->atlas = sDefaultHeadAtlasInfo[characterType];
    data->headWidth = PLAYERLIST_HEAD_TILE_SIZE;
    data->headHeight = PLAYERLIST_HEAD_TILE_SIZE;
    data->orderCount = 6;
    data->metalSheetX = 5;
    data->metalCaplessSheetX = 7;

    if (characterType == CT_TOAD) {
        const s16 order[6] = { SKIN, GLOVES, CAP, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_NONE, PLAYERLIST_HEAD_NONE };
        const s16 capless[6] = { SKIN, PLAYERLIST_HEAD_NONE, PLAYERLIST_HEAD_NONE, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_NONE, HAIR };
        memcpy(data->order, order, sizeof(order));
        memcpy(data->orderCapless, capless, sizeof(capless));
    } else {
        const s16 order[6] = { SKIN, HAIR, CAP, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_NONE };
        const s16 capless[6] = { SKIN, HAIR, PLAYERLIST_HEAD_NONE, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_NONE, HAIR };
        memcpy(data->order, order, sizeof(order));
        memcpy(data->orderCapless, capless, sizeof(capless));
    }
    data->orderCaplessCount = 6;
    data->layered = true;
}

static u8 playerlist_read_lua_order(lua_State* L, int tableIndex, const char* field, s16* output) {
    u8 count = 0;
    lua_getfield(L, tableIndex, field);
    if (lua_istable(L, -1)) {
        for (int i = 1; i <= PLAYERLIST_HEAD_ORDER_MAX; i++) {
            lua_rawgeti(L, -1, i);
            if (lua_isnil(L, -1)) {
                lua_pop(L, 1);
                break;
            }
            if (lua_isnumber(L, -1)) {
                output[count++] = (s16)lua_tointeger(L, -1);
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    return count;
}

static s32 playerlist_read_lua_integer_field(lua_State* L, int tableIndex, const char* field, s32 fallback) {
    lua_getfield(L, tableIndex, field);
    s32 value = lua_isnumber(L, -1) ? (s32)lua_tointeger(L, -1) : fallback;
    lua_pop(L, 1);
    return value;
}

static bool playerlist_lua_call_local_index(lua_State* L, int charSelectIndex, const char* method, u8 localIndex, s32* output) {
    lua_getfield(L, charSelectIndex, method);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return false;
    }
    lua_pushinteger(L, localIndex);
    if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
        lua_pop(L, 1);
        return false;
    }
    bool valid = lua_isnumber(L, -1);
    if (valid) { *output = (s32)lua_tointeger(L, -1); }
    lua_pop(L, 1);
    return valid;
}

static bool playerlist_lua_get_charselect_context(lua_State* L, u8 localIndex, int* charSelectIndex,
                                                   int* fullTableIndex, s32* characterNumber, s32* costume) {
    lua_getglobal(L, "charSelect");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        return false;
    }

    *charSelectIndex = lua_gettop(L);
    *characterNumber = 0;
    *costume = 1;
    playerlist_lua_call_local_index(L, *charSelectIndex, "character_get_current_number", localIndex, characterNumber);
    playerlist_lua_call_local_index(L, *charSelectIndex, "character_get_current_costume", localIndex, costume);

    *fullTableIndex = 0;
    lua_getfield(L, *charSelectIndex, "character_get_full_table");
    if (lua_isfunction(L, -1)) {
        if (lua_pcall(L, 0, 1, 0) == LUA_OK) {
            if (lua_istable(L, -1)) { *fullTableIndex = lua_gettop(L); }
            else { lua_pop(L, 1); }
        } else {
            lua_pop(L, 1);
        }
    } else {
        lua_pop(L, 1);
    }
    return true;
}

static bool playerlist_texture_size_supported(u8 size) {
    return size == G_IM_SIZ_4b || size == G_IM_SIZ_8b ||
           size == G_IM_SIZ_16b || size == G_IM_SIZ_32b;
}

static bool playerlist_texture_format_supported(u8 format) {
    return format == G_IM_FMT_RGBA || format == G_IM_FMT_YUV ||
           format == G_IM_FMT_CI || format == G_IM_FMT_IA || format == G_IM_FMT_I;
}

static bool playerlist_is_power_of_two(u32 value) {
    return value > 0 && (value & (value - 1)) == 0;
}

static void playerlist_validate_head_order(s16* order, u8 count) {
    for (u32 i = 0; i < count; i++) {
        if (order[i] != PLAYERLIST_HEAD_FEATURE && order[i] != PLAYERLIST_HEAD_NONE &&
            (order[i] < 0 || order[i] >= PLAYER_PART_MAX)) {
            order[i] = PLAYERLIST_HEAD_FEATURE;
        }
    }
}

static bool playerlist_lua_read_registered_head(lua_State* L, int fullTableIndex, s32 characterNumber,
                                                 s32 costume, struct PlayerlistHeadIconData* output) {
    int stackTop = lua_gettop(L);
    lua_getglobal(L, "csColorData");
    if (!lua_istable(L, -1)) {
        lua_settop(L, stackTop);
        return false;
    }
    int colorDataIndex = lua_gettop(L);
    int candidateIndex = 0;

    lua_rawgeti(L, colorDataIndex, characterNumber);
    if (lua_istable(L, -1)) {
        int characterEntryIndex = lua_gettop(L);
        lua_rawgeti(L, characterEntryIndex, 1);
        bool hasCostumeTable = lua_istable(L, -1);
        lua_pop(L, 1);
        if (hasCostumeTable) {
            lua_rawgeti(L, characterEntryIndex, costume);
            if (!lua_istable(L, -1)) {
                lua_pop(L, 1);
                lua_rawgeti(L, characterEntryIndex, 1);
            }
            if (lua_istable(L, -1)) { candidateIndex = lua_gettop(L); }
        } else {
            candidateIndex = characterEntryIndex;
        }
    } else {
        lua_pop(L, 1);
        if (fullTableIndex > 0) {
            lua_rawgeti(L, fullTableIndex, characterNumber);
            if (lua_istable(L, -1)) {
                int characterTableIndex = lua_gettop(L);
                lua_getfield(L, characterTableIndex, "nickname");
                const char* key = lua_isstring(L, -1) ? lua_tostring(L, -1) : NULL;
                if (key == NULL || key[0] == '\0') {
                    lua_pop(L, 1);
                    lua_getfield(L, characterTableIndex, "saveName");
                    key = lua_isstring(L, -1) ? lua_tostring(L, -1) : NULL;
                }
                if (key != NULL && key[0] != '\0') {
                    lua_getfield(L, colorDataIndex, key);
                    if (lua_istable(L, -1)) { candidateIndex = lua_gettop(L); }
                }
            }
        }
    }

    bool valid = false;
    if (candidateIndex > 0 && lua_istable(L, candidateIndex)) {
        lua_getfield(L, candidateIndex, "tex");
        if (lua_isuserdata(L, -1) || lua_istable(L, -1)) {
            struct TextureInfo* texture = smlua_to_texture_info(L, -1);
            if (texture != NULL && texture->texture != NULL &&
                playerlist_is_power_of_two(texture->width) &&
                playerlist_is_power_of_two(texture->height) &&
                playerlist_texture_format_supported(texture->format) &&
                playerlist_texture_size_supported(texture->size)) {
                s32 headWidth = playerlist_read_lua_integer_field(L, candidateIndex, "headWidth", PLAYERLIST_HEAD_TILE_SIZE);
                s32 headHeight = playerlist_read_lua_integer_field(L, candidateIndex, "headHeight", PLAYERLIST_HEAD_TILE_SIZE);
                if (headWidth > 0 && headHeight > 0 &&
                    headWidth <= texture->width && headHeight <= texture->height &&
                    texture->width % (u32)headWidth == 0 &&
                    texture->height % (u32)headHeight == 0) {
                    output->atlas = *texture;
                    output->headWidth = (u16)headWidth;
                    output->headHeight = (u16)headHeight;
                    output->orderCount = playerlist_read_lua_order(L, candidateIndex, "order", output->order);
                    output->orderCaplessCount = playerlist_read_lua_order(L, candidateIndex, "order_capless", output->orderCapless);
                    if (output->orderCount == 0) {
                        const s16 defaultOrder[6] = { SKIN, HAIR, CAP, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_FEATURE, PLAYERLIST_HEAD_NONE };
                        memcpy(output->order, defaultOrder, sizeof(defaultOrder));
                        output->orderCount = 6;
                    }

                    u32 columns = texture->width / (u32)headWidth;
                    u32 drawableColumns = columns > 0 ? columns - 1 : 0;
                    s32 metalSheetX = playerlist_read_lua_integer_field(L, candidateIndex, "metal_sheet_x", output->orderCount);
                    s32 metalCaplessSheetX = playerlist_read_lua_integer_field(L, candidateIndex, "metal_capless_sheet_x", output->orderCount + 1);
                    output->metalSheetX = metalSheetX >= 0 && (u32)metalSheetX < columns && metalSheetX <= INT16_MAX
                        ? (s16)metalSheetX : -1;
                    output->metalCaplessSheetX = metalCaplessSheetX >= 0 && (u32)metalCaplessSheetX < columns &&
                        metalCaplessSheetX <= INT16_MAX ? (s16)metalCaplessSheetX : -1;

                    if (output->metalSheetX >= 0 && (u32)output->metalSheetX < columns - 1) { drawableColumns--; }
                    if (output->metalCaplessSheetX >= 0 &&
                        (u32)output->metalCaplessSheetX < columns - 1 &&
                        output->metalCaplessSheetX != output->metalSheetX) { drawableColumns--; }

                    if (output->orderCount <= drawableColumns) {
                        if (output->orderCaplessCount > drawableColumns) {
                            output->orderCaplessCount = 0;
                        }
                        playerlist_validate_head_order(output->order, output->orderCount);
                        playerlist_validate_head_order(output->orderCapless, output->orderCaplessCount);
                        output->layered = true;
                        valid = true;
                    }
                }
            }
        }
        lua_pop(L, 1);
    }

    lua_settop(L, stackTop);
    return valid;
}

static bool playerlist_lua_character_is_vanilla(lua_State* L, int charSelectIndex, s32 characterNumber, s32 costume) {
    lua_getfield(L, charSelectIndex, "character_is_vanilla");
    if (lua_isfunction(L, -1)) {
        lua_pushinteger(L, characterNumber);
        if (lua_pcall(L, 1, 1, 0) == LUA_OK) {
            bool vanilla = lua_toboolean(L, -1) && costume == 1;
            lua_pop(L, 1);
            return vanilla;
        }
        lua_pop(L, 1);
        return false;
    }
    lua_pop(L, 1);
    return characterNumber == 1 && costume == 1;
}

static void playerlist_lua_read_character_color(lua_State* L, int characterTableIndex, struct DjuiColor* color) {
    lua_getfield(L, characterTableIndex, "color");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "r");
        if (lua_isnumber(L, -1)) { color->r = (u8)lua_tointeger(L, -1); }
        lua_pop(L, 1);
        lua_getfield(L, -1, "g");
        if (lua_isnumber(L, -1)) { color->g = (u8)lua_tointeger(L, -1); }
        lua_pop(L, 1);
        lua_getfield(L, -1, "b");
        if (lua_isnumber(L, -1)) { color->b = (u8)lua_tointeger(L, -1); }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

static struct DjuiColor playerlist_lua_get_character_color(lua_State* L, int charSelectIndex,
                                                            int fullTableIndex, s32 characterNumber,
                                                            s32 costume) {
    struct DjuiColor color = { 255, 255, 255, 255 };
    bool foundCurrentTable = false;

    lua_getfield(L, charSelectIndex, "character_get_current_table");
    if (lua_isfunction(L, -1)) {
        lua_pushnil(L);
        lua_pushinteger(L, costume);
        if (lua_pcall(L, 2, 1, 0) == LUA_OK) {
            if (lua_istable(L, -1)) {
                playerlist_lua_read_character_color(L, lua_gettop(L), &color);
                foundCurrentTable = true;
            }
            lua_pop(L, 1);
        } else {
            lua_pop(L, 1);
        }
    } else {
        lua_pop(L, 1);
    }

    if (!foundCurrentTable && fullTableIndex > 0) {
        lua_rawgeti(L, fullTableIndex, characterNumber);
        if (lua_istable(L, -1)) {
            playerlist_lua_read_character_color(L, lua_gettop(L), &color);
        }
        lua_pop(L, 1);
    }
    return color;
}

static bool playerlist_lua_get_life_icon(lua_State* L, int charSelectIndex, int fullTableIndex,
                                         s32 characterNumber, s32 costume, u8 localIndex,
                                         struct PlayerlistHeadIconData* output) {
    lua_getfield(L, charSelectIndex, "character_get_life_icon");
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return false;
    }

    lua_pushinteger(L, localIndex);
    if (lua_pcall(L, 1, 1, 0) != LUA_OK) {
        lua_pop(L, 1);
        return false;
    }

    bool found = false;
    if (lua_isuserdata(L, -1) || lua_istable(L, -1)) {
        struct TextureInfo* icon = smlua_to_texture_info(L, -1);
        if (icon != NULL && icon->texture != NULL && icon->width > 0 && icon->height > 0) {
            output->fallbackTexture = *icon;
            output->fallbackTextureValid = true;
            found = true;
        }
    } else if (lua_type(L, -1) == LUA_TSTRING) {
        const char* iconString = lua_tostring(L, -1);
        if (iconString != NULL && iconString[0] != '\0') {
            snprintf(output->fallbackString, sizeof(output->fallbackString), "%s", iconString);
            output->fallbackStringValid = true;
            output->fallbackColor = playerlist_lua_get_character_color(L, charSelectIndex, fullTableIndex, characterNumber, costume);
            found = true;
        }
    }
    lua_pop(L, 1);
    return found;
}

static bool playerlist_try_charselect_head(struct NetworkPlayer* np, struct PlayerlistHeadIconData* output,
                                            bool* isNonVanilla) {
    lua_State* L = gLuaState;
    *isNonVanilla = false;
    if (L == NULL) { return false; }

    int stackTop = lua_gettop(L);
    int charSelectIndex = 0;
    int fullTableIndex = 0;
    s32 characterNumber = 0;
    s32 costume = 1;
    if (!playerlist_lua_get_charselect_context(L, np->localIndex, &charSelectIndex,
                                                &fullTableIndex, &characterNumber, &costume)) {
        lua_settop(L, stackTop);
        return false;
    }

    bool registered = playerlist_lua_read_registered_head(L, fullTableIndex, characterNumber, costume, output);
    if (registered) {
        lua_settop(L, stackTop);
        return true;
    }

    bool vanilla = playerlist_lua_character_is_vanilla(L, charSelectIndex, characterNumber, costume);
    *isNonVanilla = !vanilla;
    bool fallback = false;
    if (!vanilla) {
        fallback = playerlist_lua_get_life_icon(L, charSelectIndex, fullTableIndex,
                                                characterNumber, costume, np->localIndex, output);
        if (!fallback) {
            snprintf(output->fallbackString, sizeof(output->fallbackString), "?");
            output->fallbackStringValid = true;
            output->fallbackColor = (struct DjuiColor){ 255, 255, 255, 255 };
            fallback = true;
        }
    }
    lua_settop(L, stackTop);
    return fallback;
}

static const struct TextureInfo* playerlist_get_wing_hud_texture(void) {
    f32 now = clock_elapsed();
    if (sWingHudTexture.texture != NULL) { return &sWingHudTexture; }
    if (now < sWingHudRetryAt || gLuaState == NULL) { return NULL; }
    sWingHudRetryAt = now + 5.0f;

    lua_State* L = gLuaState;
    int stackTop = lua_gettop(L);
    lua_getglobal(L, "get_texture_info");
    if (lua_isfunction(L, -1)) {
        lua_pushstring(L, "hud_wing");
        if (lua_pcall(L, 1, 1, 0) == LUA_OK) {
            if (lua_isuserdata(L, -1) || lua_istable(L, -1)) {
                struct TextureInfo* texture = smlua_to_texture_info(L, -1);
                if (texture != NULL && texture->texture != NULL && texture->width > 0 && texture->height > 0) {
                    sWingHudTexture = *texture;
                }
            }
        }
    }
    lua_settop(L, stackTop);
    return sWingHudTexture.texture != NULL ? &sWingHudTexture : NULL;
}

static void playerlist_set_head_tint(struct NetworkPlayer* np, s16 part, u8 alpha) {
    u8 red = 255, green = 255, blue = 255;
    if (part >= 0 && part < PLAYER_PART_MAX) {
        red = network_player_get_override_palette_color_channel(np, (enum PlayerPart)part, 0);
        green = network_player_get_override_palette_color_channel(np, (enum PlayerPart)part, 1);
        blue = network_player_get_override_palette_color_channel(np, (enum PlayerPart)part, 2);
    }
    gDPSetEnvColor(gDisplayListHead++, red, green, blue, alpha);
}

static void playerlist_render_head_tile(const struct PlayerlistHeadIconData* data, s32 sheetX,
                                         struct NetworkPlayer* np, s16 part, u8 alpha) {
    playerlist_set_head_tint(np, part, alpha);
    djui_gfx_render_texture_tile(data->atlas.texture, data->atlas.width, data->atlas.height,
                                 data->atlas.format, data->atlas.size,
                                 (u32)sheetX * data->headWidth, 0,
                                 data->headWidth, data->headHeight, false);
}

static bool playerlist_head_icon_render(struct DjuiBase* base) {
    struct DjuiImage* image = (struct DjuiImage*)base;
    s64 rowIndex = base->tag;
    if (rowIndex < 0 || rowIndex >= MAX_PLAYERS) { return true; }

    struct PlayerlistHeadIconData* data = &sHeadIcons[rowIndex];
    struct NetworkPlayer* np = data->player;
    struct DjuiBaseRect* comp = &base->comp;

    f32 translatedX = comp->x;
    f32 translatedY = comp->y;
    djui_gfx_position_translate(&translatedX, &translatedY);
    create_dl_translation_matrix(DJUI_MTX_PUSH, translatedX, translatedY, 0);

    f32 translatedWidth = comp->width;
    f32 translatedHeight = comp->height;
    djui_gfx_scale_translate(&translatedWidth, &translatedHeight);
    create_dl_scale_matrix(DJUI_MTX_NOPUSH, translatedWidth, translatedHeight, 1.0f);

    if (!djui_gfx_add_clipping(base)) {
        if (data->layered && data->atlas.texture != NULL && np != NULL) {
            struct MarioState* mario = np->localIndex < MAX_PLAYERS ? &gMarioStates[np->localIndex] : NULL;
            struct MarioBodyState* body = mario != NULL ? mario->marioBodyState : NULL;
            bool capless = body != NULL && body->capState == MARIO_HAS_DEFAULT_CAP_OFF;
            bool metal = body != NULL && (body->modelState & MODEL_STATE_METAL) != 0;
            u8 alpha = 255;
            if (body != NULL && (body->modelState & MODEL_STATE_NOISE_ALPHA) != 0 &&
                (np->localIndex == 0 || np->fadeOpacity >= 32)) {
                alpha = 100;
            }

            u32 columns = data->headWidth > 0 ? data->atlas.width / data->headWidth : 0;
            s32 metalSheetX = capless ? data->metalCaplessSheetX : data->metalSheetX;
            s32 otherMetalSheetX = capless ? data->metalSheetX : data->metalCaplessSheetX;
            if (metal && metalSheetX >= 0 && (u32)metalSheetX < columns) {
                playerlist_render_head_tile(data, metalSheetX, np, METAL, alpha);
            } else {
                const s16* order = data->order;
                u8 orderCount = data->orderCount;
                if (capless && data->orderCaplessCount > 0) {
                    order = data->orderCapless;
                    orderCount = data->orderCaplessCount;
                }

                u8 orderIndex = 0;
                for (u32 sheetX = 0; sheetX + 1 < columns; sheetX++) {
                    if ((s32)sheetX == metalSheetX || (s32)sheetX == otherMetalSheetX) { continue; }
                    if (orderIndex >= orderCount) { break; }
                    s16 part = order[orderIndex++];
                    if (part == PLAYERLIST_HEAD_NONE) { continue; }
                    playerlist_render_head_tile(data, (s32)sheetX, np, part, alpha);
                }
            }

            if (body != NULL && body->capState == MARIO_HAS_WING_CAP_ON) {
                const struct TextureInfo* wing = playerlist_get_wing_hud_texture();
                if (wing != NULL) {
                    if (metal) {
                        gDPSetEnvColor(gDisplayListHead++, 109, 170, 173, alpha);
                    } else {
                        gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, alpha);
                    }
                    djui_gfx_render_texture(wing->texture, wing->width, wing->height,
                                            wing->format, wing->size, false);
                }
            }
        } else {
            const struct TextureInfo* info = &image->textureInfo;
            if (info->texture != NULL && info->width > 0 && info->height > 0) {
                gDPSetEnvColor(gDisplayListHead++, base->color.r, base->color.g, base->color.b, base->color.a);
                djui_gfx_render_texture(info->texture, info->width, info->height,
                                        info->format, info->size, false);
            }
        }
    }

    gDPSetEnvColor(gDisplayListHead++, 255, 255, 255, 255);
    gSPPopMatrix(gDisplayListHead++, G_MTX_MODELVIEW);
    return true;
}

static void playerlist_update_icon(u8 row, struct NetworkPlayer* np, u8 charIndex) {
    struct PlayerlistHeadIconData* data = &sHeadIcons[row];
    f32 now = clock_elapsed();
    bool refresh = !data->queried || data->player != np ||
                   data->modelIndex != np->modelIndex ||
                   data->overrideModelIndex != np->overrideModelIndex ||
                   now >= data->refreshAt;

    if (refresh) {
        memset(data, 0, sizeof(*data));
        data->queried = true;
        data->player = np;
        data->modelIndex = np->modelIndex;
        data->overrideModelIndex = np->overrideModelIndex;
        data->refreshAt = now + 1.0f;
        data->fallbackColor = (struct DjuiColor){ 255, 255, 255, 255 };

        bool isNonVanilla = false;
        playerlist_try_charselect_head(np, data, &isNonVanilla);
        if (!data->layered && !data->fallbackTextureValid && !data->fallbackStringValid && !isNonVanilla) {
            if (playerlist_build_default_head_atlas(charIndex)) {
                playerlist_set_default_head_data(data, charIndex);
                data->player = np;
                data->modelIndex = np->modelIndex;
                data->overrideModelIndex = np->overrideModelIndex;
                data->queried = true;
                data->refreshAt = now + 1.0f;
            }
        }

        if (!data->layered && !data->fallbackTextureValid && !data->fallbackStringValid) {
            data->fallbackTexture = gCharacters[charIndex].hudHeadTexture;
            data->fallbackTextureValid = data->fallbackTexture.texture != NULL;
        }

    }

    if (data->fallbackStringValid) {
        djui_base_set_visible(&djuiHeadIconImages[row]->base, false);
        djui_base_set_visible(&djuiHeadIconTexts[row]->base, true);
        djui_text_set_text(djuiHeadIconTexts[row], data->fallbackString);
        djui_text_set_font(djuiHeadIconTexts[row], gDjuiFonts[5]);
        djui_base_set_color(&djuiHeadIconTexts[row]->base,
                            data->fallbackColor.r, data->fallbackColor.g,
                            data->fallbackColor.b, data->fallbackColor.a);
    } else {
        djui_base_set_visible(&djuiHeadIconImages[row]->base, true);
        djui_base_set_visible(&djuiHeadIconTexts[row]->base, false);
        if (!data->layered && data->fallbackTextureValid) {
            djuiHeadIconImages[row]->textureInfo = data->fallbackTexture;
        }
    }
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
        headImage->base.render = playerlist_head_icon_render;
        headImage->base.tag = i;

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
