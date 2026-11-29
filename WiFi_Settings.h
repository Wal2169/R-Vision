```cpp
#pragma once

#include <lvgl.h>
#include <WiFi.h>

// Wi-Fi settings screen objects
static lv_obj_t *wifiSettingsScreen = nullptr;
static lv_obj_t *wifiSSIDInput = nullptr;
static lv_obj_t *wifiPasswordInput = nullptr;
static lv_obj_t *wifiStatusLabel = nullptr;

// Forward declarations
static void wifiConnectButtonCallback(lv_event_t *event);
static void wifiPasswordVisibilityCallback(lv_event_t *event);

// Create the Wi-Fi settings screen
inline void createWiFiSettingsScreen()
{
    wifiSettingsScreen = lv_obj_create(NULL);

    // Dark navy background
    lv_obj_set_style_bg_color(
        wifiSettingsScreen,
        lv_color_hex(0x05090F),
        0
    );

    lv_obj_set_style_bg_opa(
        wifiSettingsScreen,
        LV_OPA_COVER,
        0
    );

    // Screen title
    lv_obj_t *title = lv_label_create(wifiSettingsScreen);
    lv_label_set_text(title, "WI-FI SETTINGS");
    lv_obj_set_style_text_color(
        title,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_set_style_text_font(
        title,
        &lv_font_montserrat_24,
        0
    );
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 25);

    // Wi-Fi network label
    lv_obj_t *ssidLabel = lv_label_create(wifiSettingsScreen);
    lv_label_set_text(ssidLabel, "Network Name");
    lv_obj_set_style_text_color(
        ssidLabel,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_align(ssidLabel, LV_ALIGN_TOP_LEFT, 100, 95);

    // Network name input
    wifiSSIDInput = lv_textarea_create(wifiSettingsScreen);
    lv_obj_set_size(wifiSSIDInput, 600, 50);
    lv_textarea_set_placeholder_text(
        wifiSSIDInput,
        "Enter Wi-Fi network name"
    );
    lv_textarea_set_one_line(wifiSSIDInput, true);
    lv_obj_align(wifiSSIDInput, LV_ALIGN_TOP_LEFT, 100, 125);

    // Password label
    lv_obj_t *passwordLabel = lv_label_create(wifiSettingsScreen);
    lv_label_set_text(passwordLabel, "Password");
    lv_obj_set_style_text_color(
        passwordLabel,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_align(passwordLabel, LV_ALIGN_TOP_LEFT, 100, 195);

    // Password input
    wifiPasswordInput = lv_textarea_create(wifiSettingsScreen);
    lv_obj_set_size(wifiPasswordInput, 600, 50);
    lv_textarea_set_placeholder_text(
        wifiPasswordInput,
        "Enter Wi-Fi password"
    );
    lv_textarea_set_one_line(wifiPasswordInput, true);
    lv_textarea_set_password_mode(wifiPasswordInput, true);
    lv_obj_align(wifiPasswordInput, LV_ALIGN_TOP_LEFT, 100, 225);

    // Connect button
    lv_obj_t *connectButton = lv_btn_create(wifiSettingsScreen);
    lv_obj_set_size(connectButton, 200, 55);
    lv_obj_align(connectButton, LV_ALIGN_TOP_MID, 0, 310);
    lv_obj_add_event_cb(
        connectButton,
        wifiConnectButtonCallback,
        LV_EVENT_CLICKED,
        NULL
    );

    lv_obj_t *connectLabel = lv_label_create(connectButton);
    lv_label_set_text(connectLabel, "CONNECT");
    lv_obj_center(connectLabel);

    // Connection status
    wifiStatusLabel = lv_label_create(wifiSettingsScreen);
    lv_label_set_text(wifiStatusLabel, "Status: Not connected");
    lv_obj_set_style_text_color(
        wifiStatusLabel,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_align(wifiStatusLabel, LV_ALIGN_TOP_MID, 0, 385);

    // Back button
    lv_obj_t *backButton = lv_btn_create(wifiSettingsScreen);
    lv_obj_set_size(backButton, 120, 45);
    lv_obj_align(backButton, LV_ALIGN_BOTTOM_LEFT, 25, -20);

    lv_obj_add_event_cb(
        backButton,
        [](lv_event_t *event)
        {
            LV_UNUSED(event);
            lv_scr_load(lv_scr_act());
        },
        LV_EVENT_CLICKED,
        NULL
    );

    lv_obj_t *backLabel = lv_label_create(backButton);
    lv_label_set_text(backLabel, "BACK");
    lv_obj_center(backLabel);
}

// Connect to the entered Wi-Fi network
static void wifiConnectButtonCallback(lv_event_t *event)
{
    LV_UNUSED(event);

    const char *ssid = lv_textarea_get_text(wifiSSIDInput);
    const char *password = lv_textarea_get_text(wifiPasswordInput);

    if (ssid == nullptr || strlen(ssid) == 0)
    {
        lv_label_set_text(
            wifiStatusLabel,
            "Please enter a network name"
        );
        return;
    }

    lv_label_set_text(wifiStatusLabel, "Connecting...");
    lv_timer_handler();

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.begin(ssid, password);

    unsigned long startTime = millis();

    while (WiFi.status() != WL_CONNECTED &&
           millis() - startTime < 100