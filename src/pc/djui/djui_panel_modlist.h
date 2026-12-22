#pragma once
#include "djui.h"

extern struct DjuiThreePanel* gDjuiModList;

struct DjuiTheme;
void djui_panel_modlist_create(UNUSED struct DjuiBase* caller);
void djui_panel_modlist_apply_tab_theme(struct DjuiTheme* theme);
