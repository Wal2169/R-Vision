#pragma once

#include <lvgl.h>
#include "Screen_Layout.h"

// ========================================
// SETTINGS BUTTON COMPONENT
// ========================================

static lv_obj_t *settingsButton = nullptr;


// ========================================
// CREATE SETTINGS BUTTON
// ========================================

inline void createSettingsButton()
{
    lv_obj_t *screen = lv_scr_act();

    settingsButton = lv_btn_create(screen);

    lv_obj_set_size(
        settingsButton,
        SETTINGS_BUTTON_WIDTH,
        SETTINGS_BUTTON_HEIGHT
    );

    // Button appearance.
    lv_obj_set_style_radius(
        settingsButton,
        14,
        LV_PART_MAIN
    );

    lv_obj_set_style_bg_color(
        settingsButton,
        lv_color_hex(0x252F3A),
        LV_PART_MAIN
    );

    lv_obj_set_style_bg_opa(
        settingsButton,
        LV_OPA_COVER,
        LV_PART_MAIN
    );

    lv_obj_set_style_border_color(
        settingsButton,
        lv_color_hex(0x536575),
        LV_PART_MAIN
    );

    lv_obj_set_style_border_width(
        settingsButton,
        2,
        LV_PART_MAIN
    );

    lv_obj_set_style_shadow_width(
        settingsButton,
        0,
        LV_PART_MAIN
    );

    lv_obj_set_style_pad_all(
        settingsButton,
        4,
        LV_PART_MAIN
    );

    // Button label.
    lv_obj_t *label = lv_label_create(settingsButton);

    lv_label_set_text(
        label,
        LV_SYMBOL_SETTINGS "  SETTINGS"
    );

    lv_obj_set_style_text_font(
        label,
        &lv_font_montserrat_16,
        0
    );

    lv_obj_set_style_text_color(
        label,
        lv_color_white(),
        0
    );

    lv_obj_center(label);

    // Position relative to the right side of the screen.
    lv_obj_align(
        settingsButton,
        LV_ALIGN_RIGHT_MID,
        -SETTINGS_BUTTON_RIGHT_OFFSET,
        SETTINGS_BUTTON_Y_OFFSET
    );
}