
#pragma once

#include <lvgl.h>
#include "Screen_Layout.h"

// ========================================
// D-PAD COMPONENT
// ========================================

//static lv_obj_t *dpadBackground = nullptr;
static lv_obj_t *dpadUpButton = nullptr;
static lv_obj_t *dpadDownButton = nullptr;
static lv_obj_t *dpadLeftButton = nullptr;
static lv_obj_t *dpadRightButton = nullptr;
static lv_obj_t *dpadCenter = nullptr;

static bool dpadExpanded = false;

// Declare the toggle function before createDPad().
static void toggleDPad(lv_event_t *event);

// Defined in Servo_Commands.h
void servoCommandSetDirection(const char *dir);

// Hold an arrow to move the camera; let go to stop.
static void dpadArrowEvent(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    const char *dir = (const char *)lv_event_get_user_data(event);

    if (code == LV_EVENT_PRESSED) {
        servoCommandSetDirection(dir);
    }
    else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        servoCommandSetDirection("stop");
    }
}


// ========================================
// CREATE A D-PAD BUTTON
// ========================================

static lv_obj_t *createDPadButton(
    lv_obj_t *parent,
    const char *symbol,
    const char *direction
)
{
    lv_obj_t *button = lv_btn_create(parent);

    // Pressing / releasing sends move / stop to the camera servos.
    lv_obj_add_event_cb(
        button,
        dpadArrowEvent,
        LV_EVENT_ALL,
        (void *)direction
    );

    lv_obj_set_size(
        button,
        DPAD_BUTTON_WIDTH,
        DPAD_BUTTON_HEIGHT
    );

    lv_obj_set_style_radius(
        button,
        14,
        LV_PART_MAIN
    );

    // Make the button background transparent.
    lv_obj_set_style_bg_opa(
        button,
        LV_OPA_TRANSP,
        LV_PART_MAIN
    );

    // Remove the border.
    lv_obj_set_style_border_width(
        button,
        0,
        LV_PART_MAIN
    );

    // Remove the shadow.
    lv_obj_set_style_shadow_width(
        button,
        0,
        LV_PART_MAIN
    );

    // Remove the padding around the label.
    lv_obj_set_style_pad_all(
        button,
        4,
        LV_PART_MAIN
    );

    // Create the arrow symbol.
    lv_obj_t *label = lv_label_create(button);

    lv_label_set_text(label, symbol);

    lv_obj_set_style_text_font(
        label,
        &lv_font_montserrat_30,
        0
    );

    lv_obj_set_style_text_color(
        label,
        lv_color_white(),
        0
    );

    lv_obj_center(label);

    return button;
}


// ========================================
// CREATE THE D-PAD
// ========================================

inline void createDPad()
{
    lv_obj_t *screen = lv_scr_act();


    // ========================================
    // UP BUTTON
    // ========================================

    dpadUpButton = createDPadButton(
        screen,
        LV_SYMBOL_UP,
        "up"
    );

    lv_obj_set_pos(
        dpadUpButton,
        DPAD_CENTER_X - DPAD_BUTTON_WIDTH / 2,
        DPAD_CENTER_Y - DPAD_BUTTON_OFFSET_Y
            - DPAD_BUTTON_HEIGHT / 2
    );


    // ========================================
    // DOWN BUTTON
    // ========================================

    dpadDownButton = createDPadButton(
        screen,
        LV_SYMBOL_DOWN,
        "down"
    );

    lv_obj_set_pos(
        dpadDownButton,
        DPAD_CENTER_X - DPAD_BUTTON_WIDTH / 2,
        DPAD_CENTER_Y + DPAD_BUTTON_OFFSET_Y
            - DPAD_BUTTON_HEIGHT / 2
    );


    // ========================================
    // LEFT BUTTON
    // ========================================

    dpadLeftButton = createDPadButton(
        screen,
        LV_SYMBOL_LEFT,
        "left"
    );

    lv_obj_set_pos(
        dpadLeftButton,
        DPAD_CENTER_X - DPAD_BUTTON_OFFSET_X
            - DPAD_BUTTON_WIDTH / 2,
        DPAD_CENTER_Y - DPAD_BUTTON_HEIGHT / 2
    );


    // ========================================
    // RIGHT BUTTON
    // ========================================

    dpadRightButton = createDPadButton(
        screen,
        LV_SYMBOL_RIGHT,
        "right"
    );

    lv_obj_set_pos(
        dpadRightButton,
        DPAD_CENTER_X + DPAD_BUTTON_OFFSET_X
            - DPAD_BUTTON_WIDTH / 2,
        DPAD_CENTER_Y - DPAD_BUTTON_HEIGHT / 2
    );


    // ========================================
    // CENTER CIRCLE
    // ========================================

    dpadCenter = lv_obj_create(screen);

    lv_obj_set_size(
        dpadCenter,
        DPAD_CENTER_SIZE,
        DPAD_CENTER_SIZE
    );

    lv_obj_set_pos(
        dpadCenter,
        DPAD_CENTER_X - DPAD_CENTER_SIZE / 2,
        DPAD_CENTER_Y - DPAD_CENTER_SIZE / 2
    );

    lv_obj_clear_flag(
        dpadCenter,
        LV_OBJ_FLAG_SCROLLABLE
    );

    lv_obj_set_style_radius(
        dpadCenter,
        LV_RADIUS_CIRCLE,
        0
    );

    lv_obj_set_style_bg_color(
        dpadCenter,
        lv_color_hex(DPAD_CENTER_COLOR),
        0
    );

    lv_obj_set_style_bg_opa(
        dpadCenter,
        LV_OPA_COVER,
        0
    );

    lv_obj_set_style_border_color(
        dpadCenter,
        lv_color_hex(DPAD_ACCENT_COLOR),
        0
    );

    lv_obj_set_style_border_width(
        dpadCenter,
        3,
        0
    );

    lv_obj_set_style_pad_all(
        dpadCenter,
        0,
        0
    );

    // Make the center circle respond to touch.
    lv_obj_add_flag(
        dpadCenter,
        LV_OBJ_FLAG_CLICKABLE
    );

    // Clicking the center circle opens or closes the D-pad.
    lv_obj_add_event_cb(
        dpadCenter,
        toggleDPad,
        LV_EVENT_CLICKED,
        nullptr
    );


    // ========================================
    // HIDE DIRECTIONAL BUTTONS AT STARTUP
    // ========================================

    lv_obj_add_flag(
        dpadUpButton,
        LV_OBJ_FLAG_HIDDEN
    );

    lv_obj_add_flag(
        dpadDownButton,
        LV_OBJ_FLAG_HIDDEN
    );

    lv_obj_add_flag(
        dpadLeftButton,
        LV_OBJ_FLAG_HIDDEN
    );

    lv_obj_add_flag(
        dpadRightButton,
        LV_OBJ_FLAG_HIDDEN
    );
}


// ========================================
// TOGGLE D-PAD VISIBILITY
// ========================================

static void toggleDPad(lv_event_t *event)
{
    (void)event;

    dpadExpanded = !dpadExpanded;

    if (dpadExpanded)
    {
        // Show all four directional buttons.
        lv_obj_clear_flag(
            dpadUpButton,
            LV_OBJ_FLAG_HIDDEN
        );

        lv_obj_clear_flag(
            dpadDownButton,
            LV_OBJ_FLAG_HIDDEN
        );

        lv_obj_clear_flag(
            dpadLeftButton,
            LV_OBJ_FLAG_HIDDEN
        );

        lv_obj_clear_flag(
            dpadRightButton,
            LV_OBJ_FLAG_HIDDEN
        );
    }
    else
    {
        // Hide all four directional buttons.
        lv_obj_add_flag(
            dpadUpButton,
            LV_OBJ_FLAG_HIDDEN
        );

        lv_obj_add_flag(
            dpadDownButton,
            LV_OBJ_FLAG_HIDDEN
        );

        lv_obj_add_flag(
            dpadLeftButton,
            LV_OBJ_FLAG_HIDDEN
        );

        lv_obj_add_flag(
            dpadRightButton,
            LV_OBJ_FLAG_HIDDEN
        );
    }
}