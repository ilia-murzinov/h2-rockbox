/***************************************************************************
 *             __________               __   ___.
 *   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
 *   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
 *   Jukebox    |    (   <_> )  \___  >    < |  \_\ (  <_> > <  <
 *   Firmware   |____|_  /\____/ \___  >__|_ \|___/\____/__\__/
 *                     \/            \/     \/
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 ****************************************************************************/

#include "config.h"
#include <stdio.h>
#include "action.h"
#include "backlight.h"
#include "bluetooth/bluetooth.h"
#include "font.h"
#include "kernel.h"
#include "lang.h"
#include "language.h"
#include "lcd.h"
#include "menu.h"
#include "misc.h"
#include "root_menu.h"
#include "settings.h"
#include "tagcache.h"
#include "yesno.h"
#include "viewport.h"
#include "ui.h"
#include "menus/exported_menus.h"

extern int bluetooth_devices_screen(void);

enum setting_row {
    SETTING_SCAN,
    SETTING_BRIGHTNESS,
    SETTING_BLUETOOTH,
    SETTING_DEVICES,
    SETTING_BT_AUDIO,
    SETTING_COUNT
};

static const char *const labels[SETTING_COUNT] = {
    [SETTING_SCAN] = "Scan library",
    [SETTING_BRIGHTNESS] = "Brightness",
    [SETTING_BLUETOOTH] = "Bluetooth",
    [SETTING_DEVICES] = "Paired devices",
    [SETTING_BT_AUDIO] = "Bluetooth audio",
};

static void draw_settings(struct viewport *vp, int selected, bool adjusting)
{
    struct viewport *last = lcd_set_viewport(vp);
    int font = ui_resolve_font(FONT_UI);
    int row_h = vp->height / SETTING_COUNT;
    ui_fill_rect(0, 0, vp->width, vp->height, UI_COL_BG);

    for (int i = 0; i < SETTING_COUNT; i++)
    {
        int y = i * row_h;
        bool active = i == selected;
        unsigned fg = active ? ui_sel_text() : UI_COL_TEXT;
        char value[24] = "";
        if (i == SETTING_BLUETOOTH)
            snprintf(value, sizeof(value), "%s",
                     global_settings.bt_enabled ? "On" : "Off");

        if (active)
            ui_selection(4, y + 2, vp->width - 8, row_h - 4);
        int right_w = i == SETTING_BRIGHTNESS ? 118 : 64;
        ui_text_vcenter(UI_MARGIN, y, row_h, font, fg, labels[i],
                        vp->width - 2 * UI_MARGIN - right_w, -1);
        if (i == SETTING_BRIGHTNESS)
        {
            int pct = global_settings.brightness * 100 / MAX_BRIGHTNESS_SETTING;
            int bar_w = 72;
            int bar_x = vp->width - UI_MARGIN - 112;
            int bar_y = y + row_h / 2 - 3;
            ui_fill_round_rect(bar_x, bar_y, bar_w, 6, 3, UI_COL_TRACK);
            ui_fill_round_rect(bar_x, bar_y, bar_w * pct / 100, 6, 3,
                               adjusting ? UI_COL_ACCENT : UI_COL_FILL);
            snprintf(value, sizeof(value), "%d%%", pct);
            ui_text_vcenter(vp->width - UI_MARGIN - 36, y, row_h, font, fg,
                            value, 36, 1);
        }
        else if (value[0])
            ui_text_vcenter(vp->width - UI_MARGIN - 64, y, row_h, font, fg,
                            value, 64, 1);
    }

    if (!ui_transition_run(vp->x, vp->y, vp->width, vp->height))
        lcd_update_viewport();
    lcd_set_viewport(last);
}

static int scan_library(void)
{
    static const char *lines[] = { "Scan the music library now?" };
    static const struct text_message question = { lines, 1 };
    if (gui_syncyesno_run(&question, NULL, NULL) != YESNO_YES)
        return 0;

    tagcache_rebuild();
    return 0;
}

static int open_bluetooth_audio(void)
{
    return do_menu(&bluetooth_menu, NULL, NULL, false);
}

int ui_settings(void)
{
    struct viewport vp;
    int selected = 0;
    bool adjusting_brightness = false;
    viewport_set_defaults(&vp, SCREEN_MAIN);
    ui_status_title("Settings");

    while (true)
    {
        draw_settings(&vp, selected, adjusting_brightness);
        int action = get_action(CONTEXT_MAINMENU, HZ);
        switch (action)
        {
            case ACTION_STD_NEXT:
            case ACTION_STD_NEXTREPEAT:
                if (selected == SETTING_BRIGHTNESS && adjusting_brightness)
                {
                    int next = global_settings.brightness + 8;
                    global_settings.brightness = MIN(next, MAX_BRIGHTNESS_SETTING);
                    backlight_set_brightness(global_settings.brightness);
                    settings_save();
                }
                else
                    selected = (selected + 1) % SETTING_COUNT;
                break;
            case ACTION_STD_PREV:
            case ACTION_STD_PREVREPEAT:
                if (selected == SETTING_BRIGHTNESS && adjusting_brightness)
                {
                    int next = global_settings.brightness - 8;
                    global_settings.brightness = MAX(next, MIN_BRIGHTNESS_SETTING);
                    backlight_set_brightness(global_settings.brightness);
                    settings_save();
                }
                else
                    selected = (selected + SETTING_COUNT - 1) % SETTING_COUNT;
                break;
            case ACTION_STD_CANCEL:
                if (adjusting_brightness)
                {
                    adjusting_brightness = false;
                    break;
                }
                ui_transition(-1);
                return GO_TO_ROOT;
            case ACTION_STD_OK:
                if (selected == SETTING_BRIGHTNESS)
                {
                    adjusting_brightness = !adjusting_brightness;
                    break;
                }
                switch (selected)
                {
                    case SETTING_SCAN:
                        scan_library();
                        break;
                    case SETTING_BRIGHTNESS:
                        break;
                    case SETTING_BLUETOOTH:
                        global_settings.bt_enabled = !global_settings.bt_enabled;
                        settings_save();
                        bluetooth_set_enabled(global_settings.bt_enabled);
                        break;
                    case SETTING_DEVICES:
                        if (bluetooth_devices_screen() == MENU_ATTACHED_USB)
                            return MENU_ATTACHED_USB;
                        break;
                    case SETTING_BT_AUDIO:
                        if (open_bluetooth_audio() == MENU_ATTACHED_USB)
                            return MENU_ATTACHED_USB;
                        break;
                }
                break;
            default:
                if (default_event_handler(action) == SYS_USB_CONNECTED)
                    return MENU_ATTACHED_USB;
                break;
        }
    }
}
