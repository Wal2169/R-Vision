#pragma once

// ========================================
// SERVO COMMANDS (screen -> camera board)
//
// While a D-pad arrow is held, a small background task sends
//   GET /servo?dir=<up|down|left|right>&speed=<1..10>
// to the camera board on port 80 every SERVO_SEND_INTERVAL_MS,
// and one "stop" when it's released. The camera board stops on its own
// if the repeats stop arriving, so a dropped link can't leave it spinning.
//
// Include AFTER Camera_Stream.h (camera IP) and Settings_Screen.h (speed).
// Runs on its own task so a slow network never freezes the screen or video.
// ========================================

#include <Arduino.h>
#include <WiFi.h>

#define SERVO_CAMERA_PORT        80
#define SERVO_SEND_INTERVAL_MS   150
#define SERVO_CONNECT_TIMEOUT_MS 300

// Current direction requested by the D-pad. Written by LVGL, read by the task.
static volatile char servoRequestedDir[8] = "stop";
static volatile bool servoStopPending = false;

// Called from the D-pad button events (LVGL task).
void servoCommandSetDirection(const char *dir)
{
    bool isStop = (strcmp(dir, "stop") == 0);

    strlcpy((char *)servoRequestedDir, dir, sizeof(servoRequestedDir));

    if (isStop) {
        servoStopPending = true;
    }
}

static bool servoSendHttp(const char *dir, int speed)
{
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }

    WiFiClient client;

    if (!client.connect(RVISION_CAMERA_IP, SERVO_CAMERA_PORT,
                        SERVO_CONNECT_TIMEOUT_MS)) {
        return false;
    }

    client.printf(
        "GET /servo?dir=%s&speed=%d HTTP/1.1\r\n"
        "Host: " RVISION_CAMERA_IP "\r\n"
        "Connection: close\r\n\r\n",
        dir, speed);

    // Wait briefly for the reply so the camera handles it before we close.
    unsigned long start = millis();
    while (client.connected() && !client.available() &&
           millis() - start < SERVO_CONNECT_TIMEOUT_MS) {
        delay(2);
    }

    client.stop();
    return true;
}

static void servoCommandTask(void *arg)
{
    LV_UNUSED(arg);

    for (;;) {
        char dir[8];
        strlcpy(dir, (const char *)servoRequestedDir, sizeof(dir));

        if (strcmp(dir, "stop") != 0) {
            // Arrow held: keep telling the camera to move.
            servoSendHttp(dir, servoSpeedSetting);
        }
        else if (servoStopPending) {
            servoStopPending = false;
            servoSendHttp("stop", servoSpeedSetting);
        }

        vTaskDelay(pdMS_TO_TICKS(SERVO_SEND_INTERVAL_MS));
    }
}

// Call once from setup().
void startServoCommands()
{
    xTaskCreatePinnedToCore(
        servoCommandTask,
        "servo_cmd",
        4096,
        nullptr,
        3,    // higher than the video task (1): a button press is sent
              // right away instead of waiting for a frame to finish decoding
        nullptr,
        0);   // core 0: away from the main loop and LVGL
}
