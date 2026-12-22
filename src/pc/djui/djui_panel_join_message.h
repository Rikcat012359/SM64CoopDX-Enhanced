#pragma once
#include "djui.h"

extern bool gDjuiPanelJoinMessageVisible;
extern float gDownloadProgress;
extern float gDownloadProgressInf;
#define DOWNLOAD_ESTIMATE_LENGTH 32
extern char gDownloadEstimate[];
#define DOWNLOAD_STATUS_LENGTH 192
extern char gDownloadStatus[];

void djui_panel_join_message_set_public_lobby(bool isPublic);
void djui_panel_join_message_set_status(const char* status);
void djui_panel_join_message_check_timeout(void);
void djui_panel_join_message_error(char* message);
void djui_panel_join_message_create(struct DjuiBase* caller);
