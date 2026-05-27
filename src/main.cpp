#include <Arduino.h>

#include "audio_task.h"
#include "config.h"
#include "logger.h"
#include "playlist.h"
#include "sd_storage.h"
#include "ui_task.h"
#include "wifi_task.h"

#include "shared.h"

static QueueHandle_t g_audioCmdQueue;
static QueueHandle_t g_trackEndQueue;
static QueueHandle_t g_wifiSignalQueue;

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== ESP32 MP3 Player ===");

    if (!sdInit()) {
        Serial.println("SD init failed — check wiring");
    } else {
        auto tracks = sdListMp3();
        Serial.printf("Found %u MP3(s) in %s\n", (unsigned)tracks.size(), MUSIC_DIR);
        for (auto& t : tracks) Serial.printf("  - %s\n", t.c_str());
    }

    loggerInit();
    playlistInit();

    g_audioCmdQueue = xQueueCreate(8, sizeof(AudioCommand));
    g_trackEndQueue = xQueueCreate(4, sizeof(TrackEndEvent));
    g_wifiSignalQueue = xQueueCreate(2, sizeof(UiSignal));

    audioTaskStart(g_audioCmdQueue, g_trackEndQueue);
    uiTaskStart(g_audioCmdQueue, g_trackEndQueue, g_wifiSignalQueue);
    wifiTaskStart(g_wifiSignalQueue, g_audioCmdQueue);

    Serial.println("Ready. Pair BT earbuds named in config.h (BT_TARGET_NAME_1).");
    Serial.println("Hold PREV+NEXT 2s for WiFi.");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
