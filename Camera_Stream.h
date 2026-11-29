#ifndef CAMERA_STREAM_H
#define CAMERA_STREAM_H

// NOTE: include this AFTER <lvgl.h> and "lvgl_v8_port.h" (your .ino already does).

#include <Arduino.h>
#include <WiFi.h>
#include <JPEGDEC.h>
#include <esp_display_panel.hpp>
#include <esp_heap_caps.h>

// The camera board makes its own Wi-Fi network and is always at this address.
#define RVISION_CAMERA_IP "192.168.4.1"
#define RVISION_CAMERA_PORT 81

#define CAMERA_CONNECT_TIMEOUT_MS 1500   // give up on one attempt after this
#define CAMERA_RETRY_MS           700    // time between attempts

#define CAMERA_MAX_JPEG_SIZE 100000
#define CAMERA_BYTES_PER_LOOP 32768

// Size of the frames the camera sends. Must match the camera sketch's
// set_framesize(): HVGA = 480x320, VGA = 640x480, QVGA = 320x240.
#define CAMERA_FRAME_W 480
#define CAMERA_FRAME_H 320

// Size the video is DRAWN at on the 800x480 screen. Any size works; the
// frame is stretched to fit (nearest-pixel, so it stays fast).
//   720 x 480 : fills the screen height, keeps the camera's shape
//               (thin 40 px bars left and right)            <- current
//   800 x 480 : fills the whole screen, picture ~10% wider than real
//   480 x 320 : no stretching, sharpest, smaller box
#define CAMERA_VIEW_W  720
#define CAMERA_VIEW_H  480

extern esp_panel::board::Board *board;

WiFiClient cameraClient;
JPEGDEC cameraJPEG;

uint8_t *cameraJPEGBuffer = nullptr;
size_t cameraJPEGSize = 0;

// LVGL canvas that owns the camera pixels. LVGL redraws it with
// everything else, so it no longer fights the display driver.
//
// Three buffers so the video task and the screen never wait on each other:
//   front - what LVGL is showing          (only LVGL touches it)
//   ready - a finished frame, not shown yet
//   back  - where the next frame is decoded (only the video task touches it)
// The video task swaps back<->ready when a frame is done; an LVGL timer
// swaps ready<->front. If the screen is busy, a newer frame simply
// replaces the waiting one, so the picture is always the freshest.
lv_obj_t *cameraCanvas = nullptr;
uint16_t *cameraCanvasBuf = nullptr;   // front
uint16_t *cameraReadyBuf = nullptr;    // ready
uint16_t *cameraBackBuf = nullptr;     // back

static portMUX_TYPE cameraSwapLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool cameraFrameWaiting = false;
static lv_timer_t *cameraShowTimer = nullptr;

bool cameraInFrame = false;
bool cameraFrameReady = false;

unsigned long cameraLastFrameTime = 0;
unsigned long cameraFrameCount = 0;


// ------------------------------------------------------------
// LVGL timer: put the newest finished frame on screen.
// Runs inside LVGL, so no extra lock is needed for the canvas.
// ------------------------------------------------------------
static void cameraShowNewFrame(lv_timer_t *timer)
{
    LV_UNUSED(timer);

    if (!cameraFrameWaiting || cameraCanvas == nullptr) {
        return;
    }

    portENTER_CRITICAL(&cameraSwapLock);
    uint16_t *shown = cameraCanvasBuf;
    cameraCanvasBuf = cameraReadyBuf;
    cameraReadyBuf = shown;
    cameraFrameWaiting = false;
    portEXIT_CRITICAL(&cameraSwapLock);

    lv_canvas_set_buffer(
        cameraCanvas,
        (void *)cameraCanvasBuf,
        CAMERA_VIEW_W,
        CAMERA_VIEW_H,
        LV_IMG_CF_TRUE_COLOR
    );

    lv_obj_invalidate(cameraCanvas);
}


// ------------------------------------------------------------
// Camera canvas (call inside lvgl_port_lock, before createMainScreen)
// ------------------------------------------------------------
void createCameraBackground()
{
    if (cameraCanvasBuf == nullptr) {

        size_t bytes = CAMERA_VIEW_W * CAMERA_VIEW_H * sizeof(uint16_t);

        cameraCanvasBuf =
            (uint16_t *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);

        if (cameraCanvasBuf == nullptr) {
            Serial.println("ERROR: Could not allocate camera canvas buffer!");
            return;
        }

        memset(cameraCanvasBuf, 0, bytes);
    }

    // Ready + back buffers (see the note at the top).
    {
        size_t bytes = CAMERA_VIEW_W * CAMERA_VIEW_H * sizeof(uint16_t);

        if (cameraBackBuf == nullptr) {
            cameraBackBuf = (uint16_t *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
        }
        if (cameraReadyBuf == nullptr) {
            cameraReadyBuf = (uint16_t *)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
        }

        if (cameraBackBuf == nullptr || cameraReadyBuf == nullptr) {
            Serial.println("ERROR: Could not allocate camera video buffers!");
        } else {
            memset(cameraBackBuf, 0, bytes);
            memset(cameraReadyBuf, 0, bytes);
        }
    }

    cameraCanvas = lv_canvas_create(lv_scr_act());

    lv_canvas_set_buffer(
        cameraCanvas,
        (void *)cameraCanvasBuf,
        CAMERA_VIEW_W,
        CAMERA_VIEW_H,
        LV_IMG_CF_TRUE_COLOR
    );

    lv_obj_align(cameraCanvas, LV_ALIGN_CENTER, 0, 0);
    lv_obj_move_background(cameraCanvas);   // keep buttons on top of the video

    // Checks for a finished frame every 10 ms (runs inside LVGL).
    if (cameraShowTimer == nullptr) {
        cameraShowTimer = lv_timer_create(cameraShowNewFrame, 10, nullptr);
    }
}


// ------------------------------------------------------------
// JPEG draw callback: copy decoded pixels into the canvas buffer
// ------------------------------------------------------------
int cameraJPEGDraw(JPEGDRAW *pDraw)
{
    uint16_t *target = (cameraBackBuf != nullptr) ? cameraBackBuf : cameraCanvasBuf;

    if (target == nullptr) {
        return 0;
    }

    int w = pDraw->iWidth;

    if (pDraw->x >= CAMERA_FRAME_W) {
        return 1;
    }

    if (pDraw->x + w > CAMERA_FRAME_W) {
        w = CAMERA_FRAME_W - pDraw->x;
    }

    for (int row = 0; row < pDraw->iHeight; row++) {

        int y = pDraw->y + row;

        if (y >= CAMERA_FRAME_H) {
            break;
        }

        const uint16_t *src = pDraw->pPixels + (row * pDraw->iWidth);

        // Which screen rows / columns this camera row / block covers.
        int dy0 = (y * CAMERA_VIEW_H) / CAMERA_FRAME_H;
        int dy1 = ((y + 1) * CAMERA_VIEW_H) / CAMERA_FRAME_H;
        int dx0 = (pDraw->x * CAMERA_VIEW_W) / CAMERA_FRAME_W;
        int dx1 = ((pDraw->x + w) * CAMERA_VIEW_W) / CAMERA_FRAME_W;

        if (dy1 <= dy0) {
            continue;   // shrinking: this camera row is skipped
        }

        uint16_t *line = &target[dy0 * CAMERA_VIEW_W];

#if (CAMERA_VIEW_W == CAMERA_FRAME_W)
        memcpy(line + dx0, src, w * sizeof(uint16_t));
#else
        // Stretch the row: each screen pixel takes the nearest camera pixel.
        for (int dx = dx0; dx < dx1; dx++) {
            int sx = (dx * CAMERA_FRAME_W) / CAMERA_VIEW_W - pDraw->x;
            line[dx] = src[sx];
        }
#endif

        // Copy it down to the other screen rows this camera row covers.
        for (int dy = dy0 + 1; dy < dy1; dy++) {
            memcpy(&target[dy * CAMERA_VIEW_W + dx0],
                   line + dx0,
                   (dx1 - dx0) * sizeof(uint16_t));
        }
    }

    return 1;
}


// ------------------------------------------------------------
// Start camera stream
// ------------------------------------------------------------
void startCameraStream()
{
    Serial.println();
    Serial.println("========== CAMERA STREAM (canvas) ==========");

    if (cameraJPEGBuffer == nullptr) {

        cameraJPEGBuffer =
            (uint8_t *)heap_caps_malloc(
                CAMERA_MAX_JPEG_SIZE, MALLOC_CAP_SPIRAM);

        if (cameraJPEGBuffer == nullptr) {
            Serial.println("ERROR: Could not allocate camera JPEG buffer!");
            return;
        }

        Serial.println("Camera: JPEG buffer allocated.");
    }

    // Don't sit here waiting for Wi-Fi: return and let loop() try again
    // shortly. (Waiting here used to freeze loop() for up to a minute.)
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("Camera: Wi-Fi not up yet, will retry.");
        return;
    }

    Serial.println("Camera: Connecting to XIAO...");

    if (!cameraClient.connect(RVISION_CAMERA_IP, RVISION_CAMERA_PORT,
                              CAMERA_CONNECT_TIMEOUT_MS)) {
        Serial.println("Camera: Failed to connect to XIAO.");
        return;
    }

    Serial.println("Camera: XIAO connected.");

    cameraClient.setNoDelay(true);

    cameraClient.print(
        "GET /stream HTTP/1.1\r\n"
        "Host: " RVISION_CAMERA_IP "\r\n"
        "Connection: keep-alive\r\n"
        "\r\n"
    );

    unsigned long headerStart = millis();
    bool headerComplete = false;
    String headerLine = "";

    while (millis() - headerStart < 5000) {

        if (cameraClient.available()) {

            char c = cameraClient.read();

            if (c == '\n') {

                if (headerLine.length() == 0) {
                    headerComplete = true;
                    break;
                }

                headerLine = "";
            }
            else if (c != '\r') {
                headerLine += c;
            }
        }
        else {
            delay(1);
        }
    }

    if (!headerComplete) {
        Serial.println("Camera: HTTP header timeout.");
        cameraClient.stop();
        return;
    }

    cameraInFrame = false;
    cameraFrameReady = false;

    Serial.println("Camera: Stream connected.");
    Serial.println("============================================");
}


// ------------------------------------------------------------
// One step of the video: reconnect if needed, read data, decode a
// finished frame. Runs in the video task below (core 0).
// ------------------------------------------------------------
static void cameraStreamStep()
{
    if (!cameraClient.connected()) {

        // Retry often (the camera may still be booting), but not so often
        // that we hammer it. Quiet while Wi-Fi itself is down.
        static unsigned long lastTry = 0;

        if (millis() - lastTry < CAMERA_RETRY_MS) {
            return;
        }

        lastTry = millis();

        if (WiFi.status() != WL_CONNECTED) {
            return;
        }

        Serial.println("Camera: Not connected, retrying...");

        cameraClient.stop();

        startCameraStream();

        return;
    }

    if (cameraJPEGBuffer == nullptr) {
        return;
    }

    size_t bytesProcessed = 0;

    static uint8_t previousByte = 0;

    // Read the network in big chunks instead of one byte per call.
    // Single-byte read() is slow and was limiting the frame rate.
    static uint8_t chunk[4096];
    static size_t chunkLen = 0;
    static size_t chunkPos = 0;

    while (bytesProcessed < CAMERA_BYTES_PER_LOOP) {

        if (chunkPos >= chunkLen) {

            int avail = cameraClient.available();

            if (avail <= 0) {
                break;
            }

            int got = cameraClient.read(
                chunk, (avail < (int)sizeof(chunk)) ? avail : sizeof(chunk));

            if (got <= 0) {
                break;
            }

            chunkLen = (size_t)got;
            chunkPos = 0;
        }

        uint8_t b = chunk[chunkPos++];

        bytesProcessed++;

        if (!cameraInFrame) {

            if (previousByte == 0xFF && b == 0xD8) {

                cameraInFrame = true;
                cameraFrameReady = false;
                cameraJPEGSize = 0;

                cameraJPEGBuffer[cameraJPEGSize++] = 0xFF;
                cameraJPEGBuffer[cameraJPEGSize++] = 0xD8;
            }

            previousByte = b;

            continue;
        }

        if (cameraJPEGSize < CAMERA_MAX_JPEG_SIZE) {

            cameraJPEGBuffer[cameraJPEGSize++] = b;
        }
        else {

            Serial.println("Camera: JPEG buffer overflow.");

            cameraInFrame = false;
            cameraFrameReady = false;
            cameraJPEGSize = 0;
            previousByte = 0;

            continue;
        }

        if (previousByte == 0xFF && b == 0xD9) {

            cameraInFrame = false;
            cameraFrameReady = true;
            previousByte = 0;

            break;
        }

        previousByte = b;
    }

    if (cameraFrameReady) {

        cameraFrameReady = false;

        unsigned long decodeStart = millis();

        bool decoded = false;

        // Decode into our own buffer (no LVGL lock needed for this part).
        if (cameraJPEG.openRAM(
                cameraJPEGBuffer,
                cameraJPEGSize,
                cameraJPEGDraw)) {

            decoded = (cameraJPEG.decode(0, 0, 0) == 1);

            cameraJPEG.close();
        }

        // Hand the finished frame over without waiting for the screen:
        // swap it into "ready"; the LVGL timer shows it on its next tick.
        if (decoded && cameraBackBuf != nullptr && cameraReadyBuf != nullptr) {

            portENTER_CRITICAL(&cameraSwapLock);
            uint16_t *finished = cameraBackBuf;
            cameraBackBuf = cameraReadyBuf;
            cameraReadyBuf = finished;
            cameraFrameWaiting = true;
            portEXIT_CRITICAL(&cameraSwapLock);
        }

        unsigned long decodeTime = millis() - decodeStart;

        cameraFrameCount++;

        unsigned long now = millis();
        unsigned long interval = 0;

        if (cameraLastFrameTime != 0) {
            interval = now - cameraLastFrameTime;
        }

        cameraLastFrameTime = now;

        float fps = 0.0;

        if (interval > 0) {
            fps = 1000.0 / interval;
        }

        if ((cameraFrameCount % 10) == 0) {

            Serial.print("Camera frame ");
            Serial.print(cameraFrameCount);
            Serial.print(" | Size: ");
            Serial.print(cameraJPEGSize);
            Serial.print(" | Decode: ");
            Serial.print(decodeTime);
            Serial.print(" ms | Interval: ");
            Serial.print(interval);
            Serial.print(" ms | FPS: ");
            Serial.print(fps, 1);
            Serial.print(" | ");
            Serial.println(decoded ? "OK" : "DECODE ERROR");
        }
    }
}


// ------------------------------------------------------------
// Video task (core 0)
//
// The ESP32-S3 has two cores. LVGL (drawing the screen) and loop() run
// on core 1. Receiving and decoding the video now runs here on core 0,
// so the next frame is decoded WHILE the screen draws the current one,
// instead of the two taking turns.
// ------------------------------------------------------------

#define CAMERA_TASK_CORE      0
#define CAMERA_TASK_PRIORITY  1      // same as the servo task: they share fairly
#define CAMERA_TASK_STACK     12288

static TaskHandle_t cameraTaskHandle = nullptr;

static void cameraStreamTask(void *arg)
{
    (void)arg;

    Serial.printf("Camera: video task running on core %d.\n", xPortGetCoreID());

    startCameraStream();

    for (;;) {
        cameraStreamStep();

        // Give Wi-Fi, the servo task and the idle task a moment.
        vTaskDelay(1);
    }
}

// Call once from setup() (replaces startCameraStream() + handleCameraStream()).
void startCameraStreamTask()
{
    if (cameraTaskHandle != nullptr) {
        return;
    }

    xTaskCreatePinnedToCore(
        cameraStreamTask,
        "cam_stream",
        CAMERA_TASK_STACK,
        nullptr,
        CAMERA_TASK_PRIORITY,
        &cameraTaskHandle,
        CAMERA_TASK_CORE);
}

// Kept so older code still compiles; the video task does this now.
void handleCameraStream()
{
}


// ------------------------------------------------------------
// Compatibility functions
// ------------------------------------------------------------
void displayCameraCapture()
{
    startCameraStream();
}

void handleCameraCapture()
{
    handleCameraStream();
}

#endif