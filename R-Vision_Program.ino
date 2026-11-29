#include <Arduino.h>
#include <esp_display_panel.hpp>
#define LV_CONF_INCLUDE_SIMPLE
#include <lvgl.h>
#include "lvgl_v8_port.h"

#include "Screen_Layout.h"
#include "DPad.h"
#include "Settings_Button.h"
#include "Main_Screen.h"
#include "WiFi_Manager.h"
#include "Settings_Screen.h"
#include "SD_Settings.h"

using namespace esp_panel::drivers;
using namespace esp_panel::board;

Board *board = nullptr;

#include "Camera_Stream.h"
#include "Servo_Commands.h"

void setup()
{
    Serial.begin(115200);
    delay(500);

    Serial.println("Starting R-Vision interface...");

    initRVisionWiFiRadio();   // <-- NEW: before the display starts

    board = new Board();
    // ... rest unchanged ...
    Serial.println("Creating display board...");
    board->init();
    Serial.println("Display board initialization call completed.");

#if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);

#if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();
    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(
            lcd->getFrameWidth() * 10
        );
    }
#endif
#endif

    Serial.println("Starting display board...");

    if (!board->begin()) {
        Serial.println("ERROR: Display board failed to start!");
        while (true) delay(1000);
    }

    Serial.println("Display board started successfully!");

    // Saved settings (servo speed, Wi-Fi network) from the SD card.
    // Must run before beginRVisionWiFi() so a saved network is used.
    sdBegin();
    sdLoadSettings();

    lvgl_port_init(board->getLCD(), board->getTouch());
    Serial.println("LVGL initialized!");

    lvgl_port_lock(-1);

    createCameraBackground();
    createMainScreen();
    createDPad();

    lvgl_port_unlock();

    Serial.println("R-Vision interface ready!");

    Serial.println("Starting Wi-Fi manager...");
    beginRVisionWiFi();
    Serial.println("Wi-Fi manager finished.");

    startServoCommands();

    // Video runs in its own task on the second core (core 0), so decoding
    // the next frame happens at the same time as drawing the screen.
    // If the camera isn't ready yet, it retries every 0.7 s on its own.
    startCameraStreamTask();
}

void loop()
{
    // Video and servo commands run in their own tasks now.
    handleRVisionWiFiClient();

    delay(20);
}