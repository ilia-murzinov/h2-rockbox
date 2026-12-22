/***************************************************************************
 *             __________               __   ___.
 *   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
 *   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
 *   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
 *   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
 *                     \/            \/     \/    \/            \/
 *
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY
 * KIND, either express or implied.
 *
 ****************************************************************************/

/* Home (PLAN.md §4.2): the menu in the left half, the playing album's
 * cover in the right half. Replaces the root menu's list.
 *
 * Wheel/Prev/Next move (wrapping), Centre opens, Back returns to the first
 * row, holding Back opens Now Playing. */

#include "config.h"
#include "action.h"
#include "audio.h"
#include "font.h"
#include "kernel.h"
#include "lang.h"
#include "language.h"
#include "lcd.h"
#include "menu.h"
#include "misc.h"
#include "root_menu.h"
#include "settings.h"
#include "tagtree.h"
#include "viewport.h"
#include "ui.h"
#ifdef HAVE_BLUETOOTH
#include "menus/exported_menus.h"
#endif

enum home_target {
    HOME_NOW_PLAYING,
    HOME_SETTINGS,
    HOME_ARTISTS,
    HOME_GENRES,
    HOME_COMPOSERS,
    HOME_PERFORMERS,
    HOME_COUNT
};

struct home_item {
    const char *label;
    int screen;     /* GO_TO_* to return, or -1: handled here */
    const char *root;
};

static const struct home_item items[HOME_COUNT] = {
    [HOME_NOW_PLAYING] = { "NOW PLAYING", GO_TO_WPS, NULL },
    [HOME_SETTINGS]    = { "SETTINGS", -1, NULL },
    [HOME_ARTISTS]     = { "ARTISTS", GO_TO_DBBROWSER, "sonix_artists" },
    [HOME_GENRES]      = { "GENRES", GO_TO_DBBROWSER, "sonix_genres" },
    [HOME_COMPOSERS]   = { "COMPOSERS", GO_TO_DBBROWSER, "sonix_composers" },
    [HOME_PERFORMERS]  = { "PERFORMERS", GO_TO_DBBROWSER, "sonix_performers" },
};

/* True when a track is loaded or can be resumed. */
static bool can_play(void)
{
    return audio_status() || global_status.resume_index != -1;
}

/* true when audio status or the playing track differs from the last call */
static bool state_changed(void)
{
    static int last_status = -1;
    static unsigned long last_hash;
    struct mp3entry *id3 = audio_status() ? audio_current_track() : NULL;
    unsigned long hash = 5381;
    if (id3)
        for (const char *p = id3->path; *p; p++)
            hash = hash * 33 + (unsigned char)*p;
    bool changed = audio_status() != last_status || hash != last_hash;
    last_status = audio_status();
    last_hash = hash;
    return changed;
}

static int visible_items(enum home_target *out)
{
    for (int i = 0; i < HOME_COUNT; i++)
        out[i] = i;
    return HOME_COUNT;
}

static const char *item_label(enum home_target t)
{
    return items[t].label;
}

void ui_home_prepare(void)
{
}

static void draw(struct viewport *vp, const enum home_target *list, int n,
                 int sel)
{
    struct viewport *last = lcd_set_viewport(vp);
    int font = ui_resolve_font(FONT_UI);

    ui_fill_rect(0, 0, vp->width, vp->height, UI_COL_BG);

    /* Six focused entries in the Sonix 2x3 home grid. */
    for (int i = 0; i < n; i++)
    {
        int cols = 2;
        int rows = 3;
        int cell_w = vp->width / cols;
        int cell_h = vp->height / rows;
        int x = (i % cols) * cell_w;
        int y = (i / cols) * cell_h;
        bool selected = i == sel;
        unsigned fg = selected ? ui_sel_text() : UI_COL_TEXT;
        if (selected)
            ui_selection(x + 4, y + 4, cell_w - 8, cell_h - 8);
        ui_text_vcenter(x + UI_MARGIN, y, cell_h, font, fg,
                        item_label(list[i]),
                        cell_w - 2 * UI_MARGIN, 0);
    }

    /* slide in if a screen change asked for it */
    if (!ui_transition_run(vp->x, vp->y, vp->width, vp->height))
        lcd_update_viewport();
    lcd_set_viewport(last);
}

/* *selected holds the selected item, so it survives a visit to another page. */
int ui_home(int *selected)
{
    enum home_target list[HOME_COUNT];
    struct viewport vp;
    int n, sel = 0;
    int target = selected ? *selected : 0;
    bool redraw = true;
    int ret = GO_TO_ROOT;

    viewport_set_defaults(&vp, SCREEN_MAIN);
    ui_status_width(LCD_WIDTH);
    ui_status_title(str(LANG_NEWUI_HOME_TITLE));

    while (true)
    {
        n = visible_items(list);
        sel = 0;
        for (int i = 0; i < n; i++)
            if ((int)list[i] == target)
                sel = i;
        target = list[sel];

        if (redraw)
        {
            draw(&vp, list, n, sel);
            redraw = false;
        }

        int action = get_action(CONTEXT_MAINMENU, HZ);
        switch (action)
        {
            case ACTION_STD_NEXT:
            case ACTION_STD_NEXTREPEAT:
                target = list[(sel + 1) % n];
                redraw = true;
                break;
            case ACTION_STD_PREV:
            case ACTION_STD_PREVREPEAT:
                target = list[(sel + n - 1) % n];
                redraw = true;
                break;
            case ACTION_STD_CANCEL:
                target = list[0];
                redraw = true;
                break;
            case ACTION_TREE_WPS:
                if (can_play())
                {
                    ret = GO_TO_WPS;
                    goto out;
                }
                break;
            case ACTION_STD_OK:
            {
                enum home_target t = list[sel];
                ui_transition(1);
                ui_status_width(0);
                if (items[t].root)
                    tagtree_select_root(items[t].root);
                if (t == HOME_SETTINGS)
                {
                    int r = ui_settings();
                    if (r == MENU_ATTACHED_USB)
                    {
                        ret = r;
                        goto out;
                    }
                    ui_transition(-1);
                    ui_status_width(LCD_WIDTH);
                    ui_status_title(str(LANG_NEWUI_HOME_TITLE));
                    redraw = true;
                    break;
                }
                ret = items[t].screen;
                goto out;
            }
            case ACTION_NONE:
                /* The status bar redraws itself; refresh playback state. */
                if (state_changed())
                    redraw = true;
                break;
            default:
                if (default_event_handler(action) == SYS_USB_CONNECTED)
                {
                    ret = MENU_ATTACHED_USB;
                    goto out;
                }
                break;
        }
    }
out:
    ui_status_width(0);
    if (selected)
        *selected = target;
    return ret;
}
