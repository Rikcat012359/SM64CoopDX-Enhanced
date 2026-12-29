#include "djui.h"
#include "pc/configfile.h"

static struct DjuiTheme sDjuiThemeLight = {
    .id = "LIGHT_THEME",
    .name = "LIGHT_THEME",
    .interactables = {
        .textColor = {
            11, 11, 11, 255
        },
        .disabledTextColor = {
            60, 60, 60, 255
        },

        .defaultRectColor = {
            222, 222, 222, 255
        },
        .cursorDownRectColor = {
            204, 228, 247, 255
        },
        .hoveredRectColor = {
            229, 241, 251, 255
        },

        .defaultBorderColor = {
            75, 75, 75, 255
        },
        .cursorDownBorderColor = {
            0, 84, 153, 255
        },
        .hoveredBorderColor = {
            0, 120, 215, 255
        }
    },
    .threePanels = {
        .rectColor = {
            0, 0, 0, 230
        },
        .borderColor = {
            0, 0, 0, 200
        }
    },
    .panels = {
        .hudFontHeader = false
    }
};

static struct DjuiTheme sDjuiThemeDark = {
    .id = "DARK_THEME",
    .name = "DARK_THEME",
    .interactables = {
        .textColor = {
            220, 220, 220, 255
        },
        .disabledTextColor = {
            140, 140, 140, 255
        },

        .defaultRectColor = {
            22, 22, 22, 255
        },
        .cursorDownRectColor = {
            100, 100, 100, 255
        },
        .hoveredRectColor = {
            80, 80, 80, 255
        },

        .defaultBorderColor = {
            75, 75, 75, 255
        },
        .cursorDownBorderColor = {
            0, 84, 153, 255
        },
        .hoveredBorderColor = {
            0, 120, 215, 255
        }
    },
    .threePanels = {
        .rectColor = {
            0, 0, 0, 230
        },
        .borderColor = {
            0, 0, 0, 200
        }
    },
    .panels = {
        .hudFontHeader = false
    }
};

static struct DjuiTheme sDjuiThemeFileSelect = {
    .id = "FILE_SELECT_THEME",
    .name = "FILE_SELECT_THEME",
    .interactables = {
        .textColor = {
            11, 11, 11, 255
        },
        .disabledTextColor = {
            60, 60, 60, 255
        },

        .defaultRectColor = {
            200, 215, 197, 255
        },
        .cursorDownRectColor = {
            204, 228, 247, 255
        },
        .hoveredRectColor = {
            229, 241, 251, 255
        },

        .defaultBorderColor = {
            74, 79, 74, 255
        },
        .cursorDownBorderColor = {
            0, 84, 153, 255
        },
        .hoveredBorderColor = {
            0, 120, 215, 255
        }
    },
    .threePanels = {
        .rectColor = {
            208, 165, 32, 255
        },
        .borderColor = {
            182, 135, 8, 255
        }
    },
    .panels = {
        .hudFontHeader = true
    }
};

static struct DjuiTheme sDjuiThemeMario = {
    .id = "MARIO_THEME",
    .name = "MARIO_THEME",
    .interactables = {
        .textColor = {
            11, 11, 11, 255
        },
        .disabledTextColor = {
            60, 60, 60, 255
        },

        .defaultRectColor = {
            255, 227, 0, 255
        },
        .cursorDownRectColor = {
            204, 228, 247, 255
        },
        .hoveredRectColor = {
            229, 241, 251, 255
        },

        .defaultBorderColor = {
            196, 165, 0, 255
        },
        .cursorDownBorderColor = {
            0, 84, 153, 255
        },
        .hoveredBorderColor = {
            0, 120, 215, 255
        }
    },
    .threePanels = {
        .rectColor = {
            76, 116, 201, 235
        },
        .borderColor = {
            255, 82, 82, 200
        }
    },
    .panels = {
        .hudFontHeader = false
    }
};

static struct DjuiTheme sDjuiThemeOdyssey = {
    .id = "ODYSSEY_THEME",
    .name = "ODYSSEY_THEME",
    .interactables = {
        .textColor = {
            11, 11, 11, 255
        },
        .disabledTextColor = {
            60, 60, 60, 255
        },

        .defaultRectColor = {
            255, 255, 255, 255
        },
        .cursorDownRectColor = {
            204, 228, 247, 255
        },
        .hoveredRectColor = {
            229, 241, 251, 255
        },

        .defaultBorderColor = {
            200, 200, 200, 255
        },
        .cursorDownBorderColor = {
            0, 84, 153, 255
        },
        .hoveredBorderColor = {
            0, 120, 215, 255
        }
    },
    .threePanels = {
        .rectColor = {
            247, 0, 37, 200
        },
        .borderColor = {
            255, 255, 255, 200
        }
    },
    .panels = {
        .hudFontHeader = false
    }
};


static struct DjuiTheme sDjuiThemeLuigi = {
    .id = "LUIGI_THEME",
    .name = "LUIGI_THEME",
    .interactables = {
        .textColor = { 245, 255, 245, 255 },
        .disabledTextColor = { 135, 155, 140, 255 },
        .defaultRectColor = { 28, 135, 57, 255 },
        .cursorDownRectColor = { 53, 190, 88, 255 },
        .hoveredRectColor = { 44, 164, 75, 255 },
        .defaultBorderColor = { 12, 75, 34, 255 },
        .cursorDownBorderColor = { 190, 255, 200, 255 },
        .hoveredBorderColor = { 100, 220, 130, 255 }
    },
    .threePanels = {
        .rectColor = { 12, 65, 35, 238 },
        .borderColor = { 60, 190, 95, 255 }
    },
    .panels = { .hudFontHeader = true }
};

static struct DjuiTheme sDjuiThemePeach = {
    .id = "PEACH_THEME",
    .name = "PEACH_THEME",
    .interactables = {
        .textColor = { 70, 35, 55, 255 },
        .disabledTextColor = { 145, 110, 125, 255 },
        .defaultRectColor = { 255, 205, 220, 255 },
        .cursorDownRectColor = { 255, 175, 200, 255 },
        .hoveredRectColor = { 255, 225, 235, 255 },
        .defaultBorderColor = { 200, 115, 145, 255 },
        .cursorDownBorderColor = { 220, 80, 135, 255 },
        .hoveredBorderColor = { 235, 135, 165, 255 }
    },
    .threePanels = {
        .rectColor = { 110, 45, 75, 238 },
        .borderColor = { 255, 180, 205, 255 }
    },
    .panels = { .hudFontHeader = false }
};

static struct DjuiTheme sDjuiThemeWario = {
    .id = "WARIO_THEME",
    .name = "WARIO_THEME",
    .interactables = {
        .textColor = { 250, 248, 225, 255 },
        .disabledTextColor = { 160, 150, 115, 255 },
        .defaultRectColor = { 115, 75, 160, 255 },
        .cursorDownRectColor = { 165, 120, 205, 255 },
        .hoveredRectColor = { 145, 95, 185, 255 },
        .defaultBorderColor = { 80, 45, 110, 255 },
        .cursorDownBorderColor = { 255, 220, 55, 255 },
        .hoveredBorderColor = { 220, 180, 50, 255 }
    },
    .threePanels = {
        .rectColor = { 45, 25, 75, 242 },
        .borderColor = { 255, 210, 40, 255 }
    },
    .panels = { .hudFontHeader = true }
};

static struct DjuiTheme sDjuiThemeSunshine = {
    .id = "SUNSHINE_THEME",
    .name = "SUNSHINE_THEME",
    .interactables = {
        .textColor = { 10, 55, 85, 255 },
        .disabledTextColor = { 100, 125, 140, 255 },
        .defaultRectColor = { 255, 208, 75, 255 },
        .cursorDownRectColor = { 255, 164, 65, 255 },
        .hoveredRectColor = { 255, 225, 125, 255 },
        .defaultBorderColor = { 195, 115, 20, 255 },
        .cursorDownBorderColor = { 0, 115, 175, 255 },
        .hoveredBorderColor = { 30, 150, 205, 255 }
    },
    .threePanels = {
        .rectColor = { 10, 110, 165, 238 },
        .borderColor = { 255, 205, 75, 255 }
    },
    .panels = { .hudFontHeader = false }
};

static struct DjuiTheme sDjuiThemeGalaxy = {
    .id = "GALAXY_THEME",
    .name = "GALAXY_THEME",
    .interactables = {
        .textColor = { 245, 245, 255, 255 },
        .disabledTextColor = { 140, 145, 170, 255 },
        .defaultRectColor = { 45, 45, 105, 255 },
        .cursorDownRectColor = { 90, 90, 180, 255 },
        .hoveredRectColor = { 67, 67, 145, 255 },
        .defaultBorderColor = { 25, 25, 70, 255 },
        .cursorDownBorderColor = { 100, 230, 255, 255 },
        .hoveredBorderColor = { 170, 130, 255, 255 }
    },
    .threePanels = {
        .rectColor = { 9, 14, 45, 242 },
        .borderColor = { 90, 110, 220, 255 }
    },
    .panels = { .hudFontHeader = true }
};

static struct DjuiTheme sDjuiThemeHighContrast = {
    .id = "HIGH_CONTRAST_THEME",
    .name = "Alto contraste",
    .interactables = {
        .textColor = { 255, 255, 255, 255 },
        .disabledTextColor = { 190, 190, 190, 255 },
        .defaultRectColor = { 0, 0, 0, 255 },
        .cursorDownRectColor = { 32, 32, 32, 255 },
        .hoveredRectColor = { 18, 18, 18, 255 },
        .defaultBorderColor = { 255, 255, 0, 255 },
        .cursorDownBorderColor = { 0, 255, 255, 255 },
        .hoveredBorderColor = { 255, 255, 0, 255 }
    },
    .threePanels = {
        .rectColor = { 0, 0, 0, 250 },
        .borderColor = { 255, 255, 0, 255 }
    },
    .panels = { .hudFontHeader = false }
};

struct DjuiTheme* gDjuiThemes[] = {
    &sDjuiThemeLight,
    &sDjuiThemeDark,
    &sDjuiThemeFileSelect,
    &sDjuiThemeMario,
    &sDjuiThemeOdyssey,
    &sDjuiThemeLuigi,
    &sDjuiThemePeach,
    &sDjuiThemeWario,
    &sDjuiThemeSunshine,
    &sDjuiThemeGalaxy,
    &sDjuiThemeHighContrast
};

static s32 sDjuiThemeOverride = -1;

struct DjuiTheme* djui_theme_get_current(void) {
    s32 themeIndex = sDjuiThemeOverride >= 0 ? sDjuiThemeOverride : (s32)configDjuiTheme;
    if (themeIndex < 0 || themeIndex >= DJUI_THEME_MAX) {
        themeIndex = DJUI_THEME_DARK;
    }
    return gDjuiThemes[themeIndex];
}

void djui_theme_set_override(enum DjuiThemeType theme) {
    if (theme >= 0 && theme < DJUI_THEME_MAX) {
        sDjuiThemeOverride = theme;
    }
}

void djui_theme_clear_override(void) {
    sDjuiThemeOverride = -1;
}

struct DjuiColor djui_theme_shade_color(struct DjuiColor color, f32 mult) {
    color.r *= mult;
    color.g *= mult;
    color.b *= mult;
    return color;
}

void djui_themes_init(void) {
    for (s32 i = 0; i < DJUI_THEME_MAX; i++) {
        gDjuiThemes[i]->name = djui_language_get("DJUI_THEMES", gDjuiThemes[i]->id);
    }
    gDjuiThemes[DJUI_THEME_HIGH_CONTRAST]->name = "Alto contraste";
}
