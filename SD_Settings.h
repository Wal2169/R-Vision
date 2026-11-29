#pragma once

// ========================================
// SD CARD SETTINGS (display board)
//
// Saves the servo speed and the Wi-Fi network to /rvision.cfg on the
// microSD card so they survive a reboot.
//
// The SD card is safe to write while the screen runs: unlike the chip's
// own flash, writing it does NOT switch off the memory cache, so it can't
// cause the "Cache disabled but cached memory region accessed" crash.
//
// Waveshare ESP32-S3-Touch-LCD-4.3 SD wiring:
//   MOSI GPIO11, SCK GPIO12, MISO GPIO13, CS = IO-expander EXIO4
//
// Include AFTER Settings_Screen.h. The Wi-Fi password is stored as
// plain text on the card.
// ========================================

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <esp_display_panel.hpp>

extern esp_panel::board::Board *board;

#define SD_PIN_MOSI      11
#define SD_PIN_SCK       12
#define SD_PIN_MISO      13
#define SD_EXPANDER_CS   4       // EXIO4 on the CH422G expander

#define SD_SETTINGS_FILE "/rvision.cfg"

bool sdCardReady = false;


// --------------------------------------------------
// Mount the card. Call once after board->begin() (the expander must be up).
// --------------------------------------------------

bool sdBegin()
{
    if (board == nullptr || board->getIO_Expander() == nullptr) {
        Serial.println("SD: IO expander not ready.");
        return false;
    }

    // The card is the only thing on this SPI bus, so hold its CS low.
    auto expander = board->getIO_Expander()->getBase();
    expander->digitalWrite(SD_EXPANDER_CS, LOW);

    SPI.begin(SD_PIN_SCK, SD_PIN_MISO, SD_PIN_MOSI, -1);

    if (!SD.begin(-1, SPI, 10000000)) {
        Serial.println("SD: no card found (settings won't be saved).");
        sdCardReady = false;
        return false;
    }

    Serial.printf("SD: card ready, %llu MB.\n", SD.cardSize() / (1024ULL * 1024ULL));
    sdCardReady = true;
    return true;
}


// --------------------------------------------------
// Save everything to the card.
// --------------------------------------------------

bool sdSaveSettings()
{
    if (!sdCardReady) {
        return false;
    }

    // Write to a temp file first, then swap, so a power cut mid-write
    // can't leave a half-written settings file.
    const char *tmpPath = "/rvision.tmp";

    File f = SD.open(tmpPath, FILE_WRITE);
    if (!f) {
        Serial.println("SD: could not open settings file for writing.");
        return false;
    }

    f.printf("servo_speed=%d\n", servoSpeedSetting);
    f.printf("wifi_ssid=%s\n", rvisionSsid);
    f.printf("wifi_pass=%s\n", rvisionPass);
    f.close();

    SD.remove(SD_SETTINGS_FILE);
    if (!SD.rename(tmpPath, SD_SETTINGS_FILE)) {
        Serial.println("SD: could not save settings file.");
        return false;
    }

    Serial.println("SD: settings saved.");
    return true;
}


// --------------------------------------------------
// Load settings from the card (if the file exists).
// Call after sdBegin() and BEFORE beginRVisionWiFi().
// --------------------------------------------------

void sdLoadSettings()
{
    if (!sdCardReady || !SD.exists(SD_SETTINGS_FILE)) {
        Serial.println("SD: no saved settings yet, using defaults.");
        return;
    }

    File f = SD.open(SD_SETTINGS_FILE, FILE_READ);
    if (!f) {
        return;
    }

    char ssid[33] = "";
    char pass[65] = "";
    bool haveSsid = false;

    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.trim();

        int eq = line.indexOf('=');
        if (eq <= 0) {
            continue;
        }

        String key = line.substring(0, eq);
        String value = line.substring(eq + 1);

        if (key == "servo_speed") {
            int v = value.toInt();
            if (v >= SERVO_SPEED_MIN && v <= SERVO_SPEED_MAX) {
                servoSpeedSetting = v;
            }
        }
        else if (key == "wifi_ssid" && value.length() > 0) {
            strlcpy(ssid, value.c_str(), sizeof(ssid));
            haveSsid = true;
        }
        else if (key == "wifi_pass") {
            strlcpy(pass, value.c_str(), sizeof(pass));
        }
    }

    f.close();

    if (haveSsid) {
        strlcpy(rvisionSsid, ssid, sizeof(rvisionSsid));
        strlcpy(rvisionPass, pass, sizeof(rvisionPass));
    }

    Serial.printf("SD: loaded settings (servo speed %d, Wi-Fi \"%s\").\n",
                  servoSpeedSetting, rvisionSsid);
}
