#pragma once
#include "djui.h"

extern struct DjuiThreePanel* gDjuiPlayerList;
extern bool gAttemptingToOpenPlayerlist;

extern u8 sPlayerListSize;
extern u8 sPageIndex;

void djui_panel_playerlist_create(UNUSED struct DjuiBase* caller);
u8 djui_panel_playerlist_get_page_count(void);
