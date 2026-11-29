
#pragma once

#include <lvgl.h>
#include "Screen_Layout.h"

// Defined in Settings_Screen.h
void openSettingsScreen();

static void settingsGearClicked(lv_event_t *event)
{
    LV_UNUSED(event);
    openSettingsScreen();
}

// ========================================
// MAIN SCREEN COMPONENT
// ========================================

inline void createMainScreen()
{
    lv_obj_t *screen = lv_scr_act();

    // ========================================
    // FULL-SCREEN BACKGROUND
    // ========================================

    lv_obj_set_style_bg_color(
        screen,
        lv_color_hex(0x05090F),
        0
    );

    lv_obj_set_style_bg_opa(
        screen,
        LV_OPA_COVER,
        0
    );

    lv_obj_clear_flag(
        screen,
        LV_OBJ_FLAG_SCROLLABLE
    );


    // ========================================
    // DECORATIVE FRAME
    // ========================================

    lv_obj_t *frame = lv_obj_create(screen);

    lv_obj_set_size(
        frame,
        SCREEN_WIDTH - 20,
        SCREEN_HEIGHT - 20
    );

    lv_obj_center(frame);

    lv_obj_clear_flag(
        frame,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_set_style_bg_opa(
        frame,
        LV_OPA_TRANSP,
        0
    );

    lv_obj_set_style_border_color(
        frame,
        lv_color_hex(0x243746),
        0
    );

    lv_obj_set_style_border_width(
        frame,
        2,
        0
    );

    lv_obj_set_style_radius(
        frame,
        12,
        0
    );

    lv_obj_set_style_pad_all(
        frame,
        0,
        0
    );


    // ========================================
    // R-VISION LOGO
    // ========================================

    lv_obj_t *logo = lv_label_create(screen);

    lv_label_set_text(
        logo,
        "R-VISION"
    );

    lv_obj_set_style_text_font(
        logo,
        &lv_font_montserrat_30,
        0
    );

    lv_obj_set_style_text_color(
        logo,
        lv_color_hex(0x38BDF8),
        0
    );

    lv_obj_align(
        logo,
        LV_ALIGN_TOP_RIGHT,
        -62,
        40
    );


    // ========================================
    // SETTINGS GEAR ICON
    // ========================================

    lv_obj_t *settingsGear = lv_label_create(screen);

    lv_label_set_text(
        settingsGear,
        LV_SYMBOL_SETTINGS
    );

    lv_obj_set_style_text_font(
        settingsGear,
        &lv_font_montserrat_30,
        0
    );

    lv_obj_set_style_text_color(
        settingsGear,
        lv_color_white(),
        0
    );

    // Position the gear directly below the logo.
    lv_obj_align_to(
        settingsGear,
        logo,
        LV_ALIGN_OUT_BOTTOM_MID,
        0,
        10
    );

    // Make the gear respond to touch.
    lv_obj_add_flag(
        settingsGear,
        LV_OBJ_FLAG_CLICKABLE
    );

    // The icon is small, so accept taps a bit around it too.
    lv_obj_set_ext_click_area(settingsGear, 20);

    // Tapping the gear opens the Settings screen.
    lv_obj_add_event_cb(
        settingsGear,
        settingsGearClicked,
        LV_EVENT_CLICKED,
        nullptr
    );


    // ========================================
    // TAGLINE (HIDDEN)
    // ========================================

    lv_obj_t *tagline = lv_label_create(screen);

    lv_label_set_text(
        tagline,
        ""
    );

    lv_obj_set_style_text_font(
        tagline,
        &lv_font_montserrat_16,
        0
    );

    lv_obj_set_style_text_color(
        tagline,
        lv_color_hex(0xD5E4EC),
        0
    );

    lv_obj_align(
        tagline,
        LV_ALIGN_TOP_RIGHT,
        -52,
        82
    );


    // ========================================
    // TIME
    // ========================================

    lv_obj_t *timeLabel = lv_label_create(screen);

    lv_label_set_text(
        timeLabel,
        "--:-- --"
    );

    lv_obj_set_style_text_font(
        timeLabel,
        &lv_font_montserrat_30,
        0
    );

    lv_obj_set_style_text_color(
        timeLabel,
        lv_color_white(),
        0
    );

    lv_obj_align(
        timeLabel,
        LV_ALIGN_TOP_RIGHT,
        -400,
        20
    );


    // ========================================
    // DATE
    // ========================================

    lv_obj_t *dateLabel = lv_label_create(screen);

    lv_label_set_text(
        dateLabel,
        "DATE NOT SET"
    );

    lv_obj_set_style_text_font(
        dateLabel,
        &lv_font_montserrat_16,
        0
    );

    lv_obj_set_style_text_color(
        dateLabel,
        lv_color_hex(0x9AAEBB),
        0
    );

    lv_obj_align(
        dateLabel,
        LV_ALIGN_TOP_RIGHT,
        -400,
        55
    );
}
