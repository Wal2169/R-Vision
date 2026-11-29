#pragma once

// ========================================
// SETTINGS SCREEN
// Opened by tapping the gear under R-VISION.
//   - Camera servo speed (1-10)
//   - Change Wi-Fi network (scan list + password + on-screen keyboard)
//
// Include AFTER WiFi_Manager.h. Everything here runs inside LVGL
// (event callbacks and lv_timers), so no extra locking is needed.
// ========================================

#include <lvgl.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include "Screen_Layout.h"

// --------------------------------------------------
// Servo speed setting
// 1 = slowest, 10 = fastest. The servo code reads this.
// Kept in RAM (resets to the default on reboot).
// --------------------------------------------------

#define SERVO_SPEED_MIN      1
#define SERVO_SPEED_MAX      10
#define SERVO_SPEED_DEFAULT  5

int servoSpeedSetting = SERVO_SPEED_DEFAULT;

// Defined in SD_Settings.h
bool sdSaveSettings();
extern bool sdCardReady;

// Set when CONNECT is tapped; the Wi-Fi network is saved to the SD card
// only once that connection actually works.
static bool wifiSaveWhenConnected = false;

// Degrees to move per D-pad step for the current speed (1..10 -> 1..10 deg).
inline int servoDegreesPerStep()
{
    return servoSpeedSetting;
}


// --------------------------------------------------
// Screen objects
// --------------------------------------------------

static lv_obj_t *settingsScreen = nullptr;
static lv_obj_t *settingsReturnScreen = nullptr;

static lv_obj_t *servoSpeedSlider = nullptr;
static lv_obj_t *servoSpeedValueLabel = nullptr;
static lv_obj_t *sdStatusLabel = nullptr;

static lv_obj_t *wifiStatusText = nullptr;
static lv_obj_t *wifiNetworkDropdown = nullptr;
static lv_obj_t *wifiScanButtonLabel = nullptr;
static lv_obj_t *wifiPasswordArea = nullptr;
static lv_obj_t *wifiMessageLabel = nullptr;
static lv_obj_t *settingsKeyboard = nullptr;

static lv_timer_t *wifiScanTimer = nullptr;
static lv_timer_t *wifiStatusTimer = nullptr;

#define SETTINGS_BG_COLOR      0x05090F
#define SETTINGS_CARD_COLOR    0x0B1118
#define SETTINGS_BORDER_COLOR  0x243746
#define SETTINGS_TEXT_DIM      0x9AAEBB


// --------------------------------------------------
// Small style helpers
// --------------------------------------------------

static lv_obj_t *settingsMakeCard(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, w, h);
    lv_obj_set_pos(card, x, y);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(card, lv_color_hex(SETTINGS_CARD_COLOR), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(SETTINGS_BORDER_COLOR), 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_pad_all(card, 16, 0);
    return card;
}

static lv_obj_t *settingsMakeLabel(lv_obj_t *parent, const char *text,
                                   const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static lv_obj_t *settingsMakeButton(lv_obj_t *parent, const char *text,
                                    int w, int h, lv_event_cb_t cb,
                                    lv_obj_t **labelOut = nullptr)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_set_size(btn, w, h);
    lv_obj_set_style_bg_color(btn, lv_color_hex(DPAD_BUTTON_COLOR), 0);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(label, lv_color_white(), 0);
    lv_obj_center(label);

    if (labelOut) {
        *labelOut = label;
    }
    return btn;
}


// --------------------------------------------------
// Servo speed
// --------------------------------------------------

static void servoSpeedUpdateLabel()
{
    lv_label_set_text_fmt(servoSpeedValueLabel, "%d / %d",
                          servoSpeedSetting, SERVO_SPEED_MAX);
}

static void sdUpdateStatusLabel(const char *extra = nullptr)
{
    if (sdStatusLabel == nullptr) {
        return;
    }

    if (!sdCardReady) {
        lv_label_set_text(sdStatusLabel,
                          LV_SYMBOL_SD_CARD "  No SD card: settings reset on reboot");
        lv_obj_set_style_text_color(sdStatusLabel, lv_color_hex(0xFBBF24), 0);
    }
    else {
        lv_label_set_text_fmt(sdStatusLabel, LV_SYMBOL_SD_CARD "  %s",
                              extra ? extra : "Settings save to SD card");
        lv_obj_set_style_text_color(sdStatusLabel, lv_color_hex(SETTINGS_TEXT_DIM), 0);
    }
}

static void servoSpeedChanged(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);
    lv_obj_t *slider = lv_event_get_target(event);

    if (code == LV_EVENT_VALUE_CHANGED) {
        servoSpeedSetting = (int)lv_slider_get_value(slider);
        servoSpeedUpdateLabel();
    }
    else if (code == LV_EVENT_RELEASED) {
        // Save once when the finger lifts, not on every tiny move.
        if (sdSaveSettings()) {
            sdUpdateStatusLabel("Saved to SD card");
        }
    }
}


// --------------------------------------------------
// Keyboard (only shown while typing the password)
// --------------------------------------------------

static void settingsHideKeyboard()
{
    if (settingsKeyboard) {
        lv_keyboard_set_textarea(settingsKeyboard, nullptr);
        lv_obj_add_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (wifiPasswordArea) {
        lv_obj_clear_state(wifiPasswordArea, LV_STATE_FOCUSED);
    }
}

static void wifiPasswordAreaEvent(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);

    if (code == LV_EVENT_FOCUSED || code == LV_EVENT_CLICKED) {
        lv_keyboard_set_textarea(settingsKeyboard, wifiPasswordArea);
        lv_obj_clear_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(settingsKeyboard);
    }
    else if (code == LV_EVENT_DEFOCUSED) {
        settingsHideKeyboard();
    }
}

static void settingsKeyboardEvent(lv_event_t *event)
{
    lv_event_code_t code = lv_event_get_code(event);

    // Checkmark (READY) or keyboard button (CANCEL) closes it.
    if (code == LV_EVENT_READY || code == LV_EVENT_CANCEL) {
        settingsHideKeyboard();
    }
}


// --------------------------------------------------
// Wi-Fi: scan for networks (async, so the screen keeps running)
// --------------------------------------------------

#define WIFI_SCAN_MAX_TRIES     5
#define WIFI_SCAN_RETRY_GAP_MS  1500

static int wifiScanTriesLeft = 0;
static bool wifiScanStoppedConnecting = false;
static bool wifiScanWaitingToRetry = false;
static unsigned long wifiScanRetryAt = 0;

// Start one async scan. Returns false if the radio refused to start it.
static bool wifiStartScan()
{
    // While the screen is NOT connected it keeps trying to join the old
    // network ("sta is connecting"), and the radio refuses to scan then.
    // Turn off auto-reconnect and cancel the connection attempt first.
    WiFi.setAutoReconnect(false);

    if (WiFi.status() != WL_CONNECTED) {
        esp_wifi_disconnect();           // cancels an in-progress connect
        wifiScanStoppedConnecting = true;
        delay(500);
    }

    // Clear any half-finished scan the radio may still be holding.
    esp_wifi_scan_stop();

    WiFi.scanDelete();
    int r = WiFi.scanNetworks(true, false);   // async, skip hidden networks

    Serial.printf("Wi-Fi scan start: %d (%s), Wi-Fi status %d\n", r,
                  r == WIFI_SCAN_RUNNING ? "running" : "radio refused",
                  (int)WiFi.status());
    return r != WIFI_SCAN_FAILED;
}

// After scanning, resume connecting if we paused it.
static void wifiResumeConnecting()
{
    rvisionScanBusy = false;
    WiFi.setAutoReconnect(true);

    if (wifiScanStoppedConnecting && WiFi.status() != WL_CONNECTED) {
        rvisionApplyIpFor(rvisionSsid);
        WiFi.begin(rvisionSsid, rvisionPass);
    }
    wifiScanStoppedConnecting = false;
}

static void wifiScanPoll(lv_timer_t *timer)
{
    LV_UNUSED(timer);

    // Waiting between retries: give the radio a moment to settle.
    if (wifiScanWaitingToRetry) {
        if ((long)(millis() - wifiScanRetryAt) < 0) {
            return;
        }
        wifiScanWaitingToRetry = false;
        wifiStartScan();
        return;   // check the result on the next poll
    }

    int n = WiFi.scanComplete();

    if (n == WIFI_SCAN_RUNNING) {
        return;
    }

    Serial.printf("Wi-Fi scan result: %d\n", n);

    // The scan failed (not "found nothing"): wait a bit, then try again.
    if (n == WIFI_SCAN_FAILED && wifiScanTriesLeft > 1) {
        wifiScanTriesLeft--;
        lv_label_set_text_fmt(wifiMessageLabel, "Radio busy, retrying (%d of %d)...",
                              WIFI_SCAN_MAX_TRIES - wifiScanTriesLeft + 1,
                              WIFI_SCAN_MAX_TRIES);
        wifiScanWaitingToRetry = true;
        wifiScanRetryAt = millis() + WIFI_SCAN_RETRY_GAP_MS;
        return;
    }

    lv_timer_pause(wifiScanTimer);
    lv_label_set_text(wifiScanButtonLabel, LV_SYMBOL_REFRESH " SCAN");

    if (n == WIFI_SCAN_FAILED) {
        lv_label_set_text(wifiMessageLabel,
                          "Scan failed. Wait a few seconds and tap SCAN again.");
        WiFi.scanDelete();
        wifiResumeConnecting();
        return;
    }

    if (n <= 0) {
        lv_label_set_text(wifiMessageLabel,
                          "No 2.4 GHz networks seen. Hotspot: keep its settings "
                          "screen open and turn on Maximize Compatibility.");
        WiFi.scanDelete();
        wifiResumeConnecting();
        return;
    }

    for (int i = 0; i < n; i++) {
        Serial.printf("  %d: \"%s\"  RSSI %d  ch %d\n", i + 1,
                      WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i));
    }

    // Build "name1\nname2\n..." skipping duplicates and hidden networks.
    String options = "";
    int added = 0;

    for (int i = 0; i < n && added < 15; i++) {
        String name = WiFi.SSID(i);
        if (name.length() == 0) {
            continue;
        }
        String check = "\n" + options + "\n";
        if (check.indexOf("\n" + name + "\n") >= 0) {
            continue;
        }
        if (added > 0) {
            options += "\n";
        }
        options += name;
        added++;
    }

    WiFi.scanDelete();
    wifiResumeConnecting();

    lv_dropdown_set_options(wifiNetworkDropdown, options.c_str());

    // Pre-select the network we're using now, if it's in the list.
    int idx = lv_dropdown_get_option_index(wifiNetworkDropdown,
                                           rvisionWiFiCurrentSsid());
    if (idx >= 0) {
        lv_dropdown_set_selected(wifiNetworkDropdown, idx);
    }

    lv_label_set_text_fmt(wifiMessageLabel, "Found %d network(s).", added);
}

static void wifiScanClicked(lv_event_t *event)
{
    LV_UNUSED(event);

    if (WiFi.scanComplete() == WIFI_SCAN_RUNNING || wifiScanWaitingToRetry) {
        return;
    }

    settingsHideKeyboard();

    // Async scan: returns right away, wifiScanPoll() picks up the result.
    wifiScanTriesLeft = WIFI_SCAN_MAX_TRIES;
    rvisionScanBusy = true;
    wifiStartScan();

    lv_label_set_text(wifiScanButtonLabel, "SCANNING...");
    lv_label_set_text(wifiMessageLabel, "Scanning for 2.4 GHz networks...");
    lv_timer_resume(wifiScanTimer);
}


// --------------------------------------------------
// Wi-Fi: connect
// --------------------------------------------------

static void wifiConnectClicked(lv_event_t *event)
{
    LV_UNUSED(event);

    char ssid[33];
    lv_dropdown_get_selected_str(wifiNetworkDropdown, ssid, sizeof(ssid));

    if (ssid[0] == '\0') {
        lv_label_set_text(wifiMessageLabel, "Pick a network first (tap SCAN).");
        return;
    }

    const char *password = lv_textarea_get_text(wifiPasswordArea);

    settingsHideKeyboard();

    rvisionWiFiConnectTo(ssid, password);
    wifiSaveWhenConnected = true;

    lv_label_set_text_fmt(wifiMessageLabel, "Connecting to \"%s\"...", ssid);
}


// --------------------------------------------------
// Wi-Fi: live status line
// --------------------------------------------------

static void wifiStatusPoll(lv_timer_t *timer)
{
    LV_UNUSED(timer);

    // A network picked in Settings is saved only once it really connects.
    if (wifiSaveWhenConnected && WiFi.status() == WL_CONNECTED) {
        wifiSaveWhenConnected = false;
        if (sdSaveSettings()) {
            sdUpdateStatusLabel("Wi-Fi network saved to SD card");
            if (wifiMessageLabel) {
                lv_label_set_text(wifiMessageLabel,
                                  "Connected. This network will be used after a reboot.");
            }
        }
    }

    if (lv_scr_act() != settingsScreen) {
        return;
    }

    if (WiFi.status() == WL_CONNECTED) {
        lv_label_set_text_fmt(
            wifiStatusText,
            LV_SYMBOL_WIFI "  %s\nIP %s   Signal %d dBm",
            rvisionWiFiCurrentSsid(),
            WiFi.localIP().toString().c_str(),
            (int)WiFi.RSSI());
        lv_obj_set_style_text_color(wifiStatusText, lv_color_hex(0x4ADE80), 0);
    }
    else {
        lv_label_set_text_fmt(
            wifiStatusText,
            LV_SYMBOL_WARNING "  Not connected\nTrying \"%s\"...",
            rvisionWiFiCurrentSsid());
        lv_obj_set_style_text_color(wifiStatusText, lv_color_hex(0xFBBF24), 0);
    }
}


// --------------------------------------------------
// Back to the main screen
// --------------------------------------------------

static void settingsBackClicked(lv_event_t *event)
{
    LV_UNUSED(event);

    settingsHideKeyboard();

    if (settingsReturnScreen) {
        lv_scr_load(settingsReturnScreen);
    }
}


// --------------------------------------------------
// Build the screen (once)
// --------------------------------------------------

static void createSettingsScreen()
{
    settingsScreen = lv_obj_create(NULL);
    lv_obj_clear_flag(settingsScreen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(settingsScreen, lv_color_hex(SETTINGS_BG_COLOR), 0);
    lv_obj_set_style_bg_opa(settingsScreen, LV_OPA_COVER, 0);

    // ---- Top bar ----
    lv_obj_t *back = settingsMakeButton(settingsScreen, LV_SYMBOL_LEFT "  BACK",
                                        130, 50, settingsBackClicked);
    lv_obj_set_pos(back, 20, 20);

    lv_obj_t *title = settingsMakeLabel(settingsScreen, "SETTINGS",
                                        &lv_font_montserrat_30, DPAD_ACCENT_COLOR);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 28);

    // ---- Left card: camera servo ----
    lv_obj_t *servoCard = settingsMakeCard(settingsScreen, 20, 90, 370, 370);

    lv_obj_t *servoTitle = settingsMakeLabel(servoCard, "CAMERA SERVO",
                                             &lv_font_montserrat_16, 0xFFFFFF);
    lv_obj_align(servoTitle, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_t *speedLabel = settingsMakeLabel(servoCard, "Speed",
                                             &lv_font_montserrat_16, SETTINGS_TEXT_DIM);
    lv_obj_align(speedLabel, LV_ALIGN_TOP_LEFT, 0, 60);

    servoSpeedValueLabel = settingsMakeLabel(servoCard, "",
                                             &lv_font_montserrat_30, DPAD_ACCENT_COLOR);
    lv_obj_align(servoSpeedValueLabel, LV_ALIGN_TOP_RIGHT, 0, 50);

    servoSpeedSlider = lv_slider_create(servoCard);
    lv_obj_set_width(servoSpeedSlider, 300);
    lv_slider_set_range(servoSpeedSlider, SERVO_SPEED_MIN, SERVO_SPEED_MAX);
    lv_slider_set_value(servoSpeedSlider, servoSpeedSetting, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(servoSpeedSlider, lv_color_hex(DPAD_ACCENT_COLOR),
                              LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(servoSpeedSlider, lv_color_hex(DPAD_ACCENT_COLOR),
                              LV_PART_KNOB);
    lv_obj_align(servoSpeedSlider, LV_ALIGN_TOP_MID, 0, 130);
    lv_obj_add_event_cb(servoSpeedSlider, servoSpeedChanged,
                        LV_EVENT_ALL, nullptr);

    lv_obj_t *slowLabel = settingsMakeLabel(servoCard, "Slow",
                                            &lv_font_montserrat_14, SETTINGS_TEXT_DIM);
    lv_obj_align(slowLabel, LV_ALIGN_TOP_LEFT, 0, 160);

    lv_obj_t *fastLabel = settingsMakeLabel(servoCard, "Fast",
                                            &lv_font_montserrat_14, SETTINGS_TEXT_DIM);
    lv_obj_align(fastLabel, LV_ALIGN_TOP_RIGHT, 0, 160);

    lv_obj_t *servoHint = settingsMakeLabel(
        servoCard,
        "How fast the camera turns\nwhen you use the D-pad.",
        &lv_font_montserrat_14, SETTINGS_TEXT_DIM);
    lv_obj_align(servoHint, LV_ALIGN_TOP_LEFT, 0, 220);

    sdStatusLabel = settingsMakeLabel(servoCard, "",
                                      &lv_font_montserrat_14, SETTINGS_TEXT_DIM);
    lv_label_set_long_mode(sdStatusLabel, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(sdStatusLabel, 338);
    lv_obj_align(sdStatusLabel, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    sdUpdateStatusLabel();

    servoSpeedUpdateLabel();

    // ---- Right card: Wi-Fi ----
    lv_obj_t *wifiCard = settingsMakeCard(settingsScreen, 410, 90, 370, 370);

    wifiStatusText = settingsMakeLabel(wifiCard, "",
                                       &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_align(wifiStatusText, LV_ALIGN_TOP_LEFT, 0, 0);

    wifiNetworkDropdown = lv_dropdown_create(wifiCard);
    lv_obj_set_width(wifiNetworkDropdown, 210);
    lv_dropdown_set_options(wifiNetworkDropdown, rvisionWiFiCurrentSsid());
    lv_obj_align(wifiNetworkDropdown, LV_ALIGN_TOP_LEFT, 0, 60);

    lv_obj_t *scanBtn = settingsMakeButton(wifiCard, LV_SYMBOL_REFRESH " SCAN",
                                           120, 42, wifiScanClicked,
                                           &wifiScanButtonLabel);
    lv_obj_align(scanBtn, LV_ALIGN_TOP_RIGHT, 0, 60);

    wifiPasswordArea = lv_textarea_create(wifiCard);
    lv_obj_set_size(wifiPasswordArea, 338, 45);
    lv_textarea_set_one_line(wifiPasswordArea, true);
    lv_textarea_set_password_mode(wifiPasswordArea, true);
    lv_textarea_set_placeholder_text(wifiPasswordArea, "Password");
    lv_obj_align(wifiPasswordArea, LV_ALIGN_TOP_LEFT, 0, 120);
    lv_obj_add_event_cb(wifiPasswordArea, wifiPasswordAreaEvent,
                        LV_EVENT_ALL, nullptr);

    lv_obj_t *connectBtn = settingsMakeButton(wifiCard, LV_SYMBOL_OK "  CONNECT",
                                              338, 50, wifiConnectClicked);
    lv_obj_align(connectBtn, LV_ALIGN_TOP_LEFT, 0, 185);

    wifiMessageLabel = settingsMakeLabel(wifiCard,
                                         "Tap SCAN to list nearby networks.",
                                         &lv_font_montserrat_14, SETTINGS_TEXT_DIM);
    lv_label_set_long_mode(wifiMessageLabel, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(wifiMessageLabel, 338);
    lv_obj_align(wifiMessageLabel, LV_ALIGN_TOP_LEFT, 0, 250);

    // ---- Keyboard (hidden until the password box is tapped) ----
    settingsKeyboard = lv_keyboard_create(settingsScreen);
    lv_obj_set_size(settingsKeyboard, SCREEN_WIDTH, 210);
    lv_obj_align(settingsKeyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(settingsKeyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(settingsKeyboard, settingsKeyboardEvent,
                        LV_EVENT_ALL, nullptr);

    // ---- Timers ----
    wifiScanTimer = lv_timer_create(wifiScanPoll, 300, nullptr);
    lv_timer_pause(wifiScanTimer);

    wifiStatusTimer = lv_timer_create(wifiStatusPoll, 500, nullptr);
}


// --------------------------------------------------
// Open the screen (called from the gear's click event)
// --------------------------------------------------

void openSettingsScreen()
{
    if (settingsScreen == nullptr) {
        createSettingsScreen();
    }

    if (lv_scr_act() != settingsScreen) {
        settingsReturnScreen = lv_scr_act();
    }

    lv_slider_set_value(servoSpeedSlider, servoSpeedSetting, LV_ANIM_OFF);
    servoSpeedUpdateLabel();
    wifiStatusPoll(nullptr);

    lv_scr_load(settingsScreen);
    wifiStatusPoll(nullptr);
}
