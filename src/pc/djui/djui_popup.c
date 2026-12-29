#include <math.h>
#include "djui.h"
#include "sounds.h"
#include "audio/external.h"
#include "pc/network/network.h"
#include "pc/utils/misc.h"
#include "pc/configfile.h"
#include "pc/lua/utils/smlua_misc_utils.h"

#define DJUI_POPUP_LIFETIME 6.0f

struct DjuiPopupList {
    struct DjuiPopup* popup;
    f32 createTime;
    struct DjuiPopupList* next;
};

static struct DjuiPopupList* sPopupListHead = NULL;
static f32 sPopupListY = 0;

static void djui_popup_add_to_list(struct DjuiPopup* popup) {
    struct DjuiPopupList* node = calloc(1, sizeof(struct DjuiPopupList));
    node->popup = popup;
    node->createTime = clock_elapsed();
    node->next = sPopupListHead;
    sPopupListHead = node;
}

static bool djui_popup_render(struct DjuiBase* base) {
    djui_rect_render(base);
    return true;
}

static void djui_popup_destroy(struct DjuiBase* base) {
    struct DjuiPopup* popup = (struct DjuiPopup*)base;
    free(popup);
}

void djui_popup_create(const char* message, int lines) {
    if (djui_is_popup_disabled()) { return; }
    struct DjuiPopup* popup = calloc(1, sizeof(struct DjuiPopup));
    struct DjuiBase* base = &popup->base;

    f32 height = lines * 32 + 32;
    djui_base_init(&gDjuiRoot->base, base, djui_popup_render, djui_popup_destroy);
    djui_base_set_alignment(base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_TOP);
    djui_base_set_location(base, 8, -height);
    djui_base_set_size(base, 400, height);
    djui_base_set_border_width(base, 4);
    djui_base_set_color(base, 0, 0, 0, 220);
    djui_base_set_border_color(base, 0, 0, 0, 180);

    struct DjuiText* text = djui_text_create(base, message);
    djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_RELATIVE);
    djui_base_set_size(&text->base, 1.0f, 1.0f);
    djui_base_set_color(&text->base, 220, 220, 220, 255);
    djui_text_set_alignment(text, DJUI_HALIGN_CENTER, DJUI_VALIGN_CENTER);
    djui_text_set_drop_shadow(text, 0, 0, 0, 64);
    popup->text = text;

    sPopupListY -= height + 4;
    djui_popup_add_to_list(popup);
    play_sound(SOUND_MENU_PINCH_MARIO_FACE, gGlobalSoundSource);
}

void djui_popup_update(void) {
    struct DjuiPopupList* node = sPopupListHead;
    struct DjuiPopupList* last = NULL;
    f32 y = sPopupListY;

    while (node != NULL) {
        struct DjuiPopupList* next = node->next;
        djui_base_set_location(&node->popup->base, 4, y);
        y += node->popup->base.height.value + 4;
        f32 elapsed = (clock_elapsed() - node->createTime);

        // fade out
        f32 alpha = fmin(DJUI_POPUP_LIFETIME - elapsed, 1.0f);
        alpha *= alpha;
        if (elapsed > DJUI_POPUP_LIFETIME) { alpha = 0; }
        djui_base_set_color(&node->popup->base, 0, 0, 0, 220 * alpha);
        djui_base_set_border_color(&node->popup->base, 0, 0, 0, 180 * alpha);
        djui_base_set_color(&node->popup->text->base, 220, 220, 220, 255 * alpha);
        djui_text_set_drop_shadow(node->popup->text, 0, 0, 0, 64 * alpha);

        // remove/deallocate popup
        if (alpha == 0) {
            if (last != NULL) { last->next = next; }
            if (node == sPopupListHead) { sPopupListHead = next; }
            djui_base_destroy(&node->popup->base);
            free(node);
            node = next;
            continue;
        }

        // iterate
        last = node;
        node = next;
    }

    // move entire popup list
    sPopupListY = sPopupListY * 0.75f + 1;
    if (sPopupListY > 4) { sPopupListY = 4; }
}

/*
 * CoopResenha notifications use an independent queue and layout.
 * They intentionally do not share the legacy popup node/list so that
 * incoming chat notifications never replace standard game popups.
 */
#include "djui_rect.h"
#include "djui_text.h"

#define DJUI_GAME_NOTIFICATION_WIDTH 600.0f
#define DJUI_GAME_NOTIFICATION_HEIGHT 132.0f
#define DJUI_GAME_NOTIFICATION_GAP 8.0f
#define DJUI_GAME_NOTIFICATION_MAX_VISIBLE 3
#define DJUI_GAME_NOTIFICATION_LIFETIME 8.0f
#define DJUI_GAME_NOTIFICATION_SLIDE 620.0f

struct DjuiGameNotification {
    struct DjuiRect* rect;
    struct DjuiText* title;
    struct DjuiText* sender;
    struct DjuiText* preview;
    struct DjuiText* context;
    f32 startTime;
    bool activated;
    struct DjuiGameNotification* next;
};

static struct DjuiGameNotification* sGameNotificationHead = NULL;

static void djui_game_notification_set_alpha(struct DjuiGameNotification* item, f32 alpha) {
    djui_base_set_color(&item->rect->base, 13, 20, 34, (u8)(238.0f * alpha));
    djui_base_set_border_color(&item->rect->base, 75, 126, 174, (u8)(230.0f * alpha));
    djui_base_set_color(&item->title->base, 230, 243, 255, (u8)(255.0f * alpha));
    djui_base_set_color(&item->sender->base, 127, 194, 255, (u8)(255.0f * alpha));
    djui_base_set_color(&item->preview->base, 230, 234, 242, (u8)(255.0f * alpha));
    djui_base_set_color(&item->context->base, 158, 174, 196, (u8)(255.0f * alpha));
}

static struct DjuiText* djui_game_notification_text(struct DjuiBase* parent, const char* value,
                                                     f32 y, f32 height, u8 r, u8 g, u8 b) {
    struct DjuiText* text = djui_text_create(parent, value ? value : "");
    djui_base_set_size_type(&text->base, DJUI_SVT_RELATIVE, DJUI_SVT_ABSOLUTE);
    djui_base_set_size(&text->base, 1.0f, height);
    djui_base_set_location(&text->base, 14.0f, y);
    djui_text_set_alignment(text, DJUI_HALIGN_LEFT, DJUI_VALIGN_CENTER);
    djui_base_set_color(&text->base, r, g, b, 255);
    djui_text_set_drop_shadow(text, 0, 0, 0, 90);
    return text;
}

void djui_notification_create(const char* title, const char* sender,
                              const char* preview, const char* context) {
    if (gDjuiRoot == NULL) { return; }

    struct DjuiGameNotification* item = calloc(1, sizeof(struct DjuiGameNotification));
    if (item == NULL) { return; }

    item->rect = djui_rect_create(&gDjuiRoot->base);
    if (item->rect == NULL) { free(item); return; }

    djui_base_set_alignment(&item->rect->base, DJUI_HALIGN_RIGHT, DJUI_VALIGN_BOTTOM);
    djui_base_set_size(&item->rect->base, DJUI_GAME_NOTIFICATION_WIDTH, DJUI_GAME_NOTIFICATION_HEIGHT);
    djui_base_set_border_width(&item->rect->base, 3.0f);
    djui_base_set_color(&item->rect->base, 13, 20, 34, 238);
    djui_base_set_border_color(&item->rect->base, 75, 126, 174, 230);

    item->title = djui_game_notification_text(&item->rect->base,
        title && title[0] ? title : "CoopResenha", 8.0f, 22.0f, 230, 243, 255);
    item->sender = djui_game_notification_text(&item->rect->base,
        sender && sender[0] ? sender : "Nova atividade", 32.0f, 20.0f, 127, 194, 255);
    item->preview = djui_game_notification_text(&item->rect->base,
        preview && preview[0] ? preview : "Nova mensagem", 54.0f, 48.0f, 230, 234, 242);
    item->context = djui_game_notification_text(&item->rect->base,
        context && context[0] ? context : "CoopResenha", 104.0f, 18.0f, 158, 174, 196);

    item->next = sGameNotificationHead;
    sGameNotificationHead = item;
}

void djui_notification_update(void) {
    struct DjuiGameNotification* item = sGameNotificationHead;
    struct DjuiGameNotification* previous = NULL;
    f32 now = clock_elapsed();
    int visibleIndex = 0;

    while (item != NULL) {
        struct DjuiGameNotification* next = item->next;

        if (!item->activated && visibleIndex < DJUI_GAME_NOTIFICATION_MAX_VISIBLE) {
            item->activated = true;
            item->startTime = now;
        }

        if (!item->activated) {
            djui_base_set_visible(&item->rect->base, false);
            previous = item;
            item = next;
            continue;
        }

        f32 elapsed = now - item->startTime;
        if (elapsed >= DJUI_GAME_NOTIFICATION_LIFETIME) {
            if (previous != NULL) { previous->next = next; }
            else { sGameNotificationHead = next; }
            djui_base_destroy(&item->rect->base);
            free(item);
            item = next;
            continue;
        }

        djui_base_set_visible(&item->rect->base, true);
        f32 slideProgress = fminf(elapsed / 0.34f, 1.0f);
        f32 slideOffset = DJUI_GAME_NOTIFICATION_SLIDE * (1.0f - slideProgress);
        f32 yOffset = 8.0f + (f32)visibleIndex * (DJUI_GAME_NOTIFICATION_HEIGHT + DJUI_GAME_NOTIFICATION_GAP);
        djui_base_set_location(&item->rect->base, 8.0f - slideOffset, yOffset);

        f32 alpha = elapsed > (DJUI_GAME_NOTIFICATION_LIFETIME - 1.0f)
            ? DJUI_GAME_NOTIFICATION_LIFETIME - elapsed : 1.0f;
        alpha = fmaxf(0.0f, fminf(alpha, 1.0f));
        djui_game_notification_set_alpha(item, alpha);

        visibleIndex++;
        previous = item;
        item = next;
    }
}

void djui_notification_shutdown(void) {
    struct DjuiGameNotification* item = sGameNotificationHead;
    sGameNotificationHead = NULL;
    while (item != NULL) {
        struct DjuiGameNotification* next = item->next;
        if (item->rect != NULL) {
            djui_base_destroy(&item->rect->base);
        }
        free(item);
        item = next;
    }
}
