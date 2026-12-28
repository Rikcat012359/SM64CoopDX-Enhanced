#pragma once
#include <time.h>
#include "pc/configfile.h"
#include "djui_chat_message.h"

#define ENHANCED_CHAT_HISTORY_MAX 100
#define ENHANCED_CHAT_HISTORY_LINE_SIZE (MAX_CONFIG_STRING + MAX_CHAT_MSG_LENGTH + 64)

struct EnhancedChatHistoryEntry {
    time_t timestamp;
    char playerName[MAX_CONFIG_STRING];
    char message[MAX_CHAT_MSG_LENGTH];
};

void djui_chat_history_add(const char* playerName, const char* message);
s32 djui_chat_history_get_count(void);
const struct EnhancedChatHistoryEntry* djui_chat_history_get_newest(s32 index);
