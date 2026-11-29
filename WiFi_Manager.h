#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>

// --------------------------------------------------
// The camera board's own Wi-Fi network (the default).
// Must match apSsid / apPassword in esp_CAM_1.ino.
// A different network can still be picked in Settings.
// --------------------------------------------------

const char *RVISION_WIFI_SSID = "R-Vision-Cam";
const char *RVISION_WIFI_PASSWORD = "rvision2026";

#define WIFI_CONNECT_TIMEOUT_MS   20000
#define WIFI_MAX_ATTEMPTS         3
#define WIFI_REBEGIN_AFTER_MS     6000    // only re-begin if auto-reconnect has failed this long

// The network currently in use. Starts as the hotspot above and can be
// changed from the Settings screen (kept in RAM only: saving to flash
// while the display runs would crash the RGB panel).
static char rvisionSsid[33] = "";
static char rvisionPass[65] = "";

static void rvisionLoadDefaultCredentials()
{
    if (rvisionSsid[0] == '\0') {
        strlcpy(rvisionSsid, RVISION_WIFI_SSID, sizeof(rvisionSsid));
        strlcpy(rvisionPass, RVISION_WIFI_PASSWORD, sizeof(rvisionPass));
    }
}

bool wifiConnected = false;

// Set by the Settings screen while it is scanning (including the pauses
// between retries), so the reconnect logic below leaves the radio alone.
volatile bool rvisionScanBusy = false;
static unsigned long wifiLostSince = 0;
static bool wifiEventsRegistered = false;


// --------------------------------------------------
// Helpers
// --------------------------------------------------

static const char *wifiReasonName(uint8_t r)
{
    switch (r) {
        case 2:   return "AUTH_EXPIRE";
        case 3:   return "AUTH_LEAVE";
        case 4:   return "ASSOC_EXPIRE (idle / inactivity)";
        case 8:   return "ASSOC_LEAVE (phone dropped us)";
        case 15:  return "4WAY_HANDSHAKE_TIMEOUT";
        case 200: return "BEACON_TIMEOUT (signal lost / hotspot asleep)";
        case 201: return "NO_AP_FOUND";
        case 202: return "AUTH_FAIL";
        case 203: return "ASSOC_FAIL";
        case 204: return "HANDSHAKE_TIMEOUT";
        case 205: return "CONNECTION_FAIL";
        default:  return "other";
    }
}

static const char *wifiStatusName(wl_status_t s)
{
    switch (s) {
        case WL_NO_SHIELD:       return "NO_SHIELD";
        case WL_IDLE_STATUS:     return "IDLE";
        case WL_NO_SSID_AVAIL:   return "NO_SSID_AVAIL (network not found)";
        case WL_SCAN_COMPLETED:  return "SCAN_COMPLETED";
        case WL_CONNECTED:       return "CONNECTED";
        case WL_CONNECT_FAILED:  return "CONNECT_FAILED (wrong password / auth)";
        case WL_CONNECTION_LOST: return "CONNECTION_LOST";
        case WL_DISCONNECTED:    return "DISCONNECTED";
        default:                 return "UNKNOWN";
    }
}

// Prints WHY the phone/ESP32 dropped the link.
static void wifiEventHandler(arduino_event_id_t event, arduino_event_info_t info)
{
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {

        uint8_t reason = info.wifi_sta_disconnected.reason;

        Serial.print("[WiFi] Disconnected. Reason ");
        Serial.print(reason);
        Serial.print(": ");
        Serial.println(wifiReasonName(reason));
    }
    else if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
        Serial.println("[WiFi] Associated with hotspot.");
    }
    else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
        Serial.print("[WiFi] Got IP: ");
        Serial.println(WiFi.localIP());
    }
}

// Set by the startup scan when the camera's own network is in range.
static bool cameraNetworkSeen = false;

static bool wifiScanForSsid()
{
    Serial.println("Scanning for 2.4 GHz networks...");

    int n = WiFi.scanNetworks();
    bool found = false;
    cameraNetworkSeen = false;

    if (n <= 0) {
        Serial.println("  No networks found.");
    }

    for (int i = 0; i < n; i++) {

        Serial.print("  ");
        Serial.print(i + 1);
        Serial.print(": \"");
        Serial.print(WiFi.SSID(i));
        Serial.print("\"  RSSI ");
        Serial.print(WiFi.RSSI(i));
        Serial.print("  ch ");
        Serial.println(WiFi.channel(i));

        if (WiFi.SSID(i) == rvisionSsid) {
            found = true;
        }

        if (WiFi.SSID(i) == RVISION_WIFI_SSID) {
            cameraNetworkSeen = true;
        }
    }

    WiFi.scanDelete();
    return found;
}


// --------------------------------------------------
// Start Wi-Fi
// --------------------------------------------------

// --------------------------------------------------
// Wi-Fi radio init. CALL THIS FIRST in setup(), BEFORE the display
// board starts. Starting Wi-Fi can touch flash (NVS / PHY calibration),
// and a flash write disables the cache. If the RGB panel is already
// running at that moment, its interrupt reads PSRAM and the chip panics
// with "Cache disabled but cached memory region accessed".
// --------------------------------------------------

static bool wifiRadioReady = false;

void initRVisionWiFiRadio()
{
    if (wifiRadioReady) {
        return;
    }

    rvisionLoadDefaultCredentials();

    if (!wifiEventsRegistered) {
        WiFi.onEvent(wifiEventHandler);
        wifiEventsRegistered = true;
    }

    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);   // the ONLY thing that reconnects normally
    WiFi.setSleep(false);

    wifiRadioReady = true;
}


// --------------------------------------------------
// Fast connect to the camera's network
// --------------------------------------------------

// Must match apChannel in esp_CAM_1.ino. Knowing the channel lets the
// radio skip searching all 13 channels.
#define RVISION_CAMERA_CHANNEL   1   // 6 was crowded by nearby networks
#define CAMERA_FAST_TIMEOUT_MS   4000

// Fixed address on the camera's network, so the screen doesn't wait for
// the camera to hand one out (DHCP). .200 is outside the range the camera
// gives to phones (.2 upward), so they never clash.
static const IPAddress CAMERA_NET_SCREEN_IP(192, 168, 4, 200);
static const IPAddress CAMERA_NET_GATEWAY(192, 168, 4, 1);
static const IPAddress CAMERA_NET_SUBNET(255, 255, 255, 0);

// Fixed IP on the camera's network, normal automatic IP (DHCP) elsewhere.
static void rvisionApplyIpFor(const char *ssid)
{
    if (strcmp(ssid, RVISION_WIFI_SSID) == 0) {
        WiFi.config(CAMERA_NET_SCREEN_IP, CAMERA_NET_GATEWAY, CAMERA_NET_SUBNET);
    } else {
        WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
    }
}

// One connection attempt. channel 0 = search all channels.
static bool rvisionTryConnect(const char *ssid, const char *pass,
                              int channel, unsigned long timeoutMs)
{
    // If Settings is scanning right now, let it finish first:
    // starting a connection would make the scan fail.
    while (rvisionScanBusy) {
        delay(100);
    }

    Serial.printf("Connecting to \"%s\"%s...\n", ssid,
                  channel ? " (fast, known channel)" : "");

    rvisionApplyIpFor(ssid);
    WiFi.begin(ssid, pass, channel);

    unsigned long start = millis();

    while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
        delay(50);
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("Connected in %lu ms.\n", millis() - start);
        return true;
    }

    Serial.printf("Not connected (%s).\n", wifiStatusName(WiFi.status()));
    WiFi.disconnect(false, false);
    delay(50);
    return false;
}


void beginRVisionWiFi()
{
    Serial.println();
    Serial.println("=== WiFi_Manager v8 (fast connect to camera network) ===");
    Serial.println("Compiled from: " __FILE__);
    Serial.println("Starting Wi-Fi manager...");

    // Normally already done by initRVisionWiFiRadio() before the display
    // started; this is a no-op in that case.
    initRVisionWiFiRadio();

    // Drop any half-open link, but do NOT erase saved Wi-Fi data:
    // erasing writes to flash, which disables the cache.
    WiFi.disconnect(false, false);
    delay(50);

    unsigned long t0 = millis();

    // 1) Camera network first. No scan, known channel, fixed IP: this is
    //    the fast path and usually connects in about 1 second.
    bool ok = rvisionTryConnect(RVISION_WIFI_SSID, RVISION_WIFI_PASSWORD,
                                RVISION_CAMERA_CHANNEL, CAMERA_FAST_TIMEOUT_MS);

    // Channel changed in the camera sketch? Try once more on any channel.
    if (!ok) {
        ok = rvisionTryConnect(RVISION_WIFI_SSID, RVISION_WIFI_PASSWORD,
                               0, CAMERA_FAST_TIMEOUT_MS);
    }

    if (ok) {
        strlcpy(rvisionSsid, RVISION_WIFI_SSID, sizeof(rvisionSsid));
        strlcpy(rvisionPass, RVISION_WIFI_PASSWORD, sizeof(rvisionPass));
    }
    // 2) Camera not on yet: try a different network saved in Settings.
    else if (strcmp(rvisionSsid, RVISION_WIFI_SSID) != 0) {
        Serial.println("Camera network not found, trying the saved network.");
        ok = rvisionTryConnect(rvisionSsid, rvisionPass, 0, WIFI_CONNECT_TIMEOUT_MS);
    }
    // 3) Nothing yet: point the background retries at the camera network,
    //    so the screen joins it as soon as the camera is switched on.
    else {
        Serial.println("Camera network not found yet: is the camera board on?");
        Serial.println("The screen will keep trying in the background.");
    }

    if (!ok) {
        strlcpy(rvisionSsid, RVISION_WIFI_SSID, sizeof(rvisionSsid));
        strlcpy(rvisionPass, RVISION_WIFI_PASSWORD, sizeof(rvisionPass));
    }

    Serial.printf("Wi-Fi startup took %lu ms.\n", millis() - t0);

    if (WiFi.status() == WL_CONNECTED) {

        wifiConnected = true;
        wifiLostSince = 0;

        Serial.println("Wi-Fi connected!");
        Serial.print("Display IP address: ");
        Serial.println(WiFi.localIP());
        Serial.print("Gateway: ");
        Serial.println(WiFi.gatewayIP());
        Serial.print("Signal (RSSI): ");
        Serial.println(WiFi.RSSI());
        Serial.print("Channel: ");
        Serial.println(WiFi.channel());

    } else {

        wifiConnected = false;
        wifiLostSince = millis();

        Serial.print("Wi-Fi connection failed. Final status: ");
        Serial.println(wifiStatusName(WiFi.status()));
    }
}


// --------------------------------------------------
// Handle Wi-Fi (call from loop)
// Auto-reconnect does the normal work. We only intervene if
// the link has been down for a long time, and then we do a
// clean begin() instead of fighting auto-reconnect every few
// seconds (that caused connect/disconnect loops).
// --------------------------------------------------

void handleRVisionWiFiClient()
{
    if (WiFi.status() == WL_CONNECTED) {

        if (!wifiConnected) {
            wifiConnected = true;
            wifiLostSince = 0;
            Serial.print("Wi-Fi up. IP: ");
            Serial.println(WiFi.localIP());
        }

        return;
    }

    if (wifiConnected) {
        wifiConnected = false;
        wifiLostSince = millis();
        Serial.println("Wi-Fi connection lost.");
    }

    if (wifiLostSince == 0) {
        wifiLostSince = millis();
    }

    // Don't restart the connection in the middle of a Settings scan:
    // that cancels the scan and it reports "no networks found".
    if (rvisionScanBusy || WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
        wifiLostSince = millis();
        return;
    }

    if (millis() - wifiLostSince > WIFI_REBEGIN_AFTER_MS) {

        wifiLostSince = millis();

        Serial.println("Wi-Fi: down too long, restarting connection...");
        WiFi.disconnect();
        delay(100);
        rvisionApplyIpFor(rvisionSsid);
        WiFi.begin(rvisionSsid, rvisionPass);
    }
}


// --------------------------------------------------
// Switch to a different network (used by the Settings screen).
// Non-blocking: handleRVisionWiFiClient() reports the result.
// --------------------------------------------------

void rvisionWiFiConnectTo(const char *ssid, const char *password)
{
    if (ssid == nullptr || ssid[0] == '\0') {
        return;
    }

    strlcpy(rvisionSsid, ssid, sizeof(rvisionSsid));
    strlcpy(rvisionPass, password ? password : "", sizeof(rvisionPass));

    Serial.print("Wi-Fi: switching to \"");
    Serial.print(rvisionSsid);
    Serial.println("\"");

    wifiConnected = false;
    wifiLostSince = millis();

    WiFi.disconnect(false, false);   // no flash erase
    rvisionApplyIpFor(rvisionSsid);
    WiFi.begin(rvisionSsid, rvisionPass);
}

const char *rvisionWiFiCurrentSsid()
{
    return rvisionSsid;
}

#endif