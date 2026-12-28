#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "pc/fs/fs.h"
#include "djui_chat_history.h"

#define ENHANCED_CHAT_HISTORY_FILE "enhanced_chat_history.txt"
#define ENHANCED_CHAT_HISTORY_LINE_SIZE (MAX_CONFIG_STRING + MAX_CHAT_MSG_LENGTH + 64)

static struct EnhancedChatHistoryEntry sEntries[ENHANCED_CHAT_HISTORY_MAX];
static s32 sEntryCount = 0;
static bool sLoaded = false;

static void chat_history_copy_clean(char* destination, size_t destinationSize, const char* source) {
    if (destination == NULL || destinationSize == 0) { return; }
    destination[0] = '\0';
    if (source == NULL) { return; }

    size_t out = 0;
    for (size_t i = 0; source[i] != '\0' && out + 1 < destinationSize; i++) {
        unsigned char c = (unsigned char)source[i];
        if (c < 32 || c == 127) {
            destination[out++] = ' ';
        } else {
            destination[out++] = (char)c;
        }
    }
    destination[out] = '\0';
}

static void chat_history_insert(time_t timestamp, const char* playerName, const char* message) {
    if (sEntryCount >= ENHANCED_CHAT_HISTORY_MAX) {
        memmove(&sEntries[0], &sEntries[1],
                sizeof(sEntries[0]) * (ENHANCED_CHAT_HISTORY_MAX - 1));
        sEntryCount = ENHANCED_CHAT_HISTORY_MAX - 1;
    }

    struct EnhancedChatHistoryEntry* entry = &sEntries[sEntryCount++];
    entry->timestamp = timestamp;
    chat_history_copy_clean(entry->playerName, sizeof(entry->playerName), playerName);
    chat_history_copy_clean(entry->message, sizeof(entry->message), message);
}

static void chat_history_load(void) {
    if (sLoaded) { return; }
    sLoaded = true;

    FILE* file = fopen(fs_get_write_path(ENHANCED_CHAT_HISTORY_FILE), "r");
    if (file == NULL) { return; }

    char line[ENHANCED_CHAT_HISTORY_LINE_SIZE];
    while (fgets(line, sizeof(line), file) != NULL) {
        char* firstTab = strchr(line, '\t');
        if (firstTab == NULL) { continue; }
        *firstTab = '\0';

        char* secondTab = strchr(firstTab + 1, '\t');
        if (secondTab == NULL) { continue; }
        *secondTab = '\0';

        char* end = NULL;
        long long rawTimestamp = strtoll(line, &end, 10);
        if (end == line) { continue; }

        char* message = secondTab + 1;
        message[strcspn(message, "\r\n")] = '\0';
        chat_history_insert((time_t)rawTimestamp, firstTab + 1, message);
    }

    fclose(file);
}

static void chat_history_save(void) {
    FILE* file = fopen(fs_get_write_path(ENHANCED_CHAT_HISTORY_FILE), "w");
    if (file == NULL) { return; }

    for (s32 i = 0; i < sEntryCount; i++) {
        const struct EnhancedChatHistoryEntry* entry = &sEntries[i];
        fprintf(file, "%lld\t%s\t%s\n",
                (long long)entry->timestamp, entry->playerName, entry->message);
    }
    fclose(file);
}

void djui_chat_history_add(const char* playerName, const char* message) {
    if (message == NULL || message[0] == '\0') { return; }
    chat_history_load();
    chat_history_insert(time(NULL), playerName, message);
    chat_history_save();
}

s32 djui_chat_history_get_count(void) {
    chat_history_load();
    return sEntryCount;
}

const struct EnhancedChatHistoryEntry* djui_chat_history_get_newest(s32 index) {
    chat_history_load();
    if (index < 0 || index >= sEntryCount) { return NULL; }
    return &sEntries[sEntryCount - index - 1];
}
