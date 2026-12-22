#include <stdio.h>
#include <string.h>
#include "game/characters.h"
#include "../network.h"
#include "pc/mods/mod.h"
#include "pc/lua/smlua.h"
#include "pc/lua/smlua_utils.h"
#include "pc/debuglog.h"


#define ANIM_TEST_PAYLOAD_LENGTH 17

static u16 anim_test_read_u16(const u8 *data) {
    return (u16)data[0] | ((u16)data[1] << 8);
}

static s16 anim_test_read_s16(const u8 *data) {
    return (s16)anim_test_read_u16(data);
}

// Returns true when a bytestring belongs to Anim-Tester. The sender is always
// resolved by the network layer; a client cannot choose another player's ID.
static bool network_handle_anim_test_payload(struct Packet *p, u8 *payload, u16 length, u16 payloadOffset, bool outgoing) {
    if (payload == NULL || length != ANIM_TEST_PAYLOAD_LENGTH
        || memcmp(payload, "ATST", 4) != 0 || payload[4] != 1 || payload[6] > 1) {
        return false;
    }

    u8 sourceGlobalIndex = payload[5];
    struct NetworkPlayer *np = NULL;

    if (outgoing) {
        np = &gNetworkPlayers[0];
        sourceGlobalIndex = np->globalIndex;
    } else if (p == NULL) {
        return false;
    } else if (gNetworkType == NT_SERVER) {
        if (p->localIndex == 0 || p->localIndex >= MAX_PLAYERS || !gNetworkPlayers[p->localIndex].connected) {
            return false;
        }
        np = &gNetworkPlayers[p->localIndex];
        sourceGlobalIndex = np->globalIndex;
    } else if (gNetworkPlayerServer != NULL && p->localIndex == gNetworkPlayerServer->localIndex) {
        // Server-relayed broadcast: server has already stamped the real sender ID.
        np = network_player_from_global_index(sourceGlobalIndex);
        if (np == NULL || np->localIndex == 0) { return false; }
    } else {
        // Direct peer packet: derive the sender from its authenticated local slot.
        if (p->localIndex == 0 || p->localIndex >= MAX_PLAYERS || !gNetworkPlayers[p->localIndex].connected) {
            return false;
        }
        np = &gNetworkPlayers[p->localIndex];
        sourceGlobalIndex = np->globalIndex;
    }

    if (np == NULL) { return false; }
    payload[5] = sourceGlobalIndex;
    if (!outgoing && p != NULL) {
        p->buffer[payloadOffset + 5] = sourceGlobalIndex;
    }

    s16 animation = (s16)anim_test_read_u16(&payload[7]);
    s16 frame = anim_test_read_s16(&payload[9]);
    s16 height = anim_test_read_s16(&payload[11]);
    u8 hand = payload[13];
    u8 eye = payload[14];
    u16 restart = anim_test_read_u16(&payload[15]);

    // These enum endpoints match the native Mario hand/eye constants.
    if (animation < 0 || animation >= CHAR_ANIM_MAX || frame < -1 || frame > 1024
        || height < 0 || height > 149 || hand > 5 || eye > 8) {
        return false;
    }

    bool changed = np->animTesterActive != (payload[6] != 0)
        || np->animTesterAnimation != animation
        || np->animTesterRestart != restart;
    np->animTesterActive = payload[6] != 0;
    np->animTesterAnimation = animation;
    np->animTesterFrame = frame;
    np->animTesterHeight = height;
    np->animTesterHand = hand;
    np->animTesterEye = eye;
    np->animTesterRestart = restart;
    if (changed || !np->animTesterActive) {
        np->animTesterApplied = false;
    }
    return true;
}

void network_send_lua_custom(bool broadcast) {
    lua_State* L = gLuaState;
    u16 zero = 0;
    s32 paramIndex = 1;

    if (!L) {
        LOG_ERROR("Sent lua custom packet when lua is dead");
        return;
    }

    // figure out mod index
    if (gLuaActiveMod == NULL) {
        LOG_LUA_LINE("Could not figure out the current active mod!");
        return;
    }
    u16 modIndex = gLuaActiveMod->networkIndex;

    // get local index
    s32 toLocalIndex = 0;
    if (!broadcast) {
        toLocalIndex = smlua_to_integer(L, paramIndex++);
        if (toLocalIndex <= 0 || toLocalIndex >= MAX_PLAYERS) {
            LOG_LUA_LINE("Tried to send packet to invalid local index: %d", toLocalIndex)
            return;
        }
        if (!gSmLuaConvertSuccess) {
            LOG_LUA("Invalid 'localIndex' type");
            return;
        }
    }

    // get reliability
    bool reliability = smlua_to_boolean(L, paramIndex++);
    if (!gSmLuaConvertSuccess) {
        LOG_LUA("Invalid 'reliable' type");
        return;
    }

    // write packet header
    struct Packet p = { 0 };
    packet_init(&p, PACKET_LUA_CUSTOM, reliability, PLMT_NONE);
    packet_write(&p, &modIndex, sizeof(u16));
    u8* keyCount = &p.buffer[p.cursor];
    packet_write(&p, &zero, sizeof(u8));

    // make sure value passed in is a table
    s32 tableIndex = paramIndex;
    if (lua_type(L, tableIndex) != LUA_TTABLE) {
        LOG_LUA_LINE("Tried to send a packet with a non-table");
        return;
    }

    // iterate table
    s32 iterateIndex = lua_gettop(L);
    lua_pushnil(L);  // first key
    while (lua_next(L, iterateIndex) != 0) {
        // convert and write key
        struct LSTNetworkType lntKey = smlua_to_lnt(L, -2);
        if (!gSmLuaConvertSuccess) {
            LOG_LUA_LINE("Failed to convert key to LNT (tx)");
            return;
        }
        if (!packet_write_lnt(&p, &lntKey)) {
            return;
        }

        // convert and write value
        struct LSTNetworkType lntValue = smlua_to_lnt(L, -1);
        if (!gSmLuaConvertSuccess) {
            LOG_LUA_LINE("Failed to convert value to LNT (tx)");
            return;
        }
        if (!packet_write_lnt(&p, &lntValue)) {
            return;
        }

        // increment key count
        *keyCount = *keyCount + 1;
        lua_pop(L, 1); // pop value
    }
    lua_pop(L, 1); // pop key

    // send packet
    if (broadcast) {
        network_send(&p);
    } else {
        network_send_to(toLocalIndex, &p);
    }
}

void network_receive_lua_custom(struct Packet* p) {
    lua_State* L = gLuaState;
    u16 modIndex = 0;
    u8  keyCount = 0;
    packet_read(p, &modIndex, sizeof(u16));
    packet_read(p, &keyCount, sizeof(u8));

    if (!L) {
        LOG_ERROR("Received lua custom packet when lua is dead");
        return;
    }

    lua_newtable(L);
    s32 tableIndex = lua_gettop(L);
    for(u16 i = 0; i < keyCount; i++) {
        struct LSTNetworkType lntKey = { 0 };
        if (!packet_read_lnt(p, &lntKey)) {
            LOG_LUA_LINE("Failed to convert key to LNT (rx)");
            return;
        }
        smlua_push_lnt(&lntKey);

        struct LSTNetworkType lntValue = { 0 };
        if (!packet_read_lnt(p, &lntValue)) {
            LOG_LUA_LINE("Failed to convert value to LNT (rx)");
            return;
        }
        smlua_push_lnt(&lntValue);

        lua_settable(L, -3);
    }

    smlua_call_event_hooks(HOOK_ON_PACKET_RECEIVE, modIndex, tableIndex);
    lua_pop(L, 1); // pop table
}

  ////////////////
 // bytestring //
////////////////

#define MAX_BYTESTRING_LENGTH (PACKET_LENGTH - 15)

void network_send_lua_custom_bytestring(bool broadcast) {
    lua_State* L = gLuaState;
    s32 paramIndex = 1;

    if (!L) {
        LOG_ERROR("Sent lua custom bytestring packet when lua is dead");
        return;
    }

    // figure out mod index
    if (gLuaActiveMod == NULL) {
        LOG_LUA_LINE("Could not figure out the current active mod!");
        return;
    }
    u16 modIndex = gLuaActiveMod->networkIndex;

    // get local index
    s32 toLocalIndex = 0;
    if (!broadcast) {
        toLocalIndex = smlua_to_integer(L, paramIndex++);
        if (toLocalIndex <= 0 || toLocalIndex >= MAX_PLAYERS) {
            LOG_LUA_LINE("Tried to send bytestring packet to invalid local index: %d", toLocalIndex)
            return;
        }
        if (!gSmLuaConvertSuccess) {
            LOG_LUA("Invalid 'localIndex' type");
            return;
        }
    }

    // get reliability
    bool reliability = smlua_to_boolean(L, paramIndex++);
    if (!gSmLuaConvertSuccess) {
        LOG_LUA("Invalid 'reliable' type");
        return;
    }

    // write packet header
    struct Packet p = { 0 };
    packet_init(&p, PACKET_LUA_CUSTOM_BYTESTRING, reliability, PLMT_NONE);
    packet_write(&p, &modIndex, sizeof(u16));

    // make sure value passed in is a string
    s32 bytestringIndex = paramIndex;
    if (lua_type(L, bytestringIndex) != LUA_TSTRING) {
        LOG_LUA_LINE("Tried to send a bytestring packet with a non-string");
        return;
    }

    // get string information
    size_t totalLength = 0;
    const char* bytestring = lua_tolstring(L, bytestringIndex, &totalLength);

    // check length
    if (totalLength <= 0 || totalLength > MAX_BYTESTRING_LENGTH) {
        LOG_LUA_LINE("Tried to send a bytestring packet with an invalid length '%llu'. Must be above 0 and below '%u'", (u64)totalLength, MAX_BYTESTRING_LENGTH);
    }

    // write length
    u16 bytestringLength = totalLength;
    packet_write(&p, &bytestringLength, sizeof(u16));

    // Apply the local copy before sending so the sender uses the same native
    // render path as peers. Stamp the real global player ID into the packet.
    char animTestPayload[ANIM_TEST_PAYLOAD_LENGTH];
    const char *sendBytestring = bytestring;
    if (totalLength == ANIM_TEST_PAYLOAD_LENGTH && memcmp(bytestring, "ATST", 4) == 0) {
        memcpy(animTestPayload, bytestring, ANIM_TEST_PAYLOAD_LENGTH);
        if (network_handle_anim_test_payload(NULL, (u8 *)animTestPayload, (u16)totalLength, 0, true)) {
            sendBytestring = animTestPayload;
        }
    }

    // write bytestring
    packet_write(&p, (char*)sendBytestring, totalLength);

    // send packet
    if (broadcast) {
        network_send(&p);
    } else {
        network_send_to(toLocalIndex, &p);
    }
}

void network_receive_lua_custom_bytestring(struct Packet* p) {
    lua_State* L = gLuaState;
    u16 modIndex = 0;
    u16 bytestringLength = 0;
    packet_read(p, &modIndex, sizeof(u16));
    packet_read(p, &bytestringLength, sizeof(u16));

    if (p->error || bytestringLength == 0 || bytestringLength > MAX_BYTESTRING_LENGTH) {
        LOG_ERROR("Received lua custom bytestring packet with an invalid length");
        return;
    }

    // read byte string
    static char sBytestring[MAX_BYTESTRING_LENGTH + 1] = "";
    u16 bytestringOffset = p->cursor;
    packet_read(p, &sBytestring, bytestringLength);

    if (p->error) {
        LOG_ERROR("Received malformed lua custom bytestring packet");
        return;
    }
    sBytestring[bytestringLength] = '\\0';
    network_handle_anim_test_payload(p, (u8 *)sBytestring, bytestringLength, bytestringOffset, false);

    if (!L) {
        LOG_ERROR("Received lua custom bytestring packet when lua is dead");
        return;
    }

    // push bytestring
    lua_pushlstring(L, sBytestring, bytestringLength);
    s32 bytestringIndex = lua_gettop(L);

    // call hook
    smlua_call_event_hooks(HOOK_ON_PACKET_BYTESTRING_RECEIVE, modIndex, bytestringIndex);
    lua_pop(L, 1); // pop bytestring
}
