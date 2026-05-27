#include "ui_task.h"
#include "audio_task.h"
#include "config.h"
#include "logger.h"
#include "playlist.h"
#include "wifi_task.h"

#include <U8g2lib.h>
#include <Wire.h>

static U8G2_SSD1306_128X64_NONAME_F_HW_I2C g_display(U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA);

static QueueHandle_t g_audioCmd = nullptr;
static QueueHandle_t g_endQueue = nullptr;
static QueueHandle_t g_wifiSignal = nullptr;

static char g_overlay[32] = "";
static uint32_t g_overlayUntil = 0;
static int g_batteryPercent = -1;
static uint32_t g_lastBatteryRead = 0;

static bool readBtn(int pin) { return digitalRead(pin) == LOW; }

struct BtnState {
    bool down = false;
    uint32_t downAt = 0;
};

static bool shortPress(BtnState& b, int pin) {
    bool pressed = readBtn(pin);
    uint32_t now = millis();
    if (pressed && !b.down) {
        b.down = true;
        b.downAt = now;
    }
    if (!pressed && b.down) {
        b.down = false;
        uint32_t held = now - b.downAt;
        if (held >= DEBOUNCE_MS && held < PLAYLIST_HOLD_MS) return true;
    }
    return false;
}

static bool held(int pin, uint32_t ms) {
    if (!readBtn(pin)) return false;
    uint32_t start = millis();
    while (readBtn(pin)) {
        if (millis() - start >= ms) return true;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return false;
}

static void sendAudio(AudioCmd c) {
    AudioCommand cmd{c};
    xQueueSend(g_audioCmd, &cmd, 0);
}

static void showOverlay(const char* text, uint32_t ms = 1500) {
    strncpy(g_overlay, text, sizeof(g_overlay) - 1);
    g_overlay[sizeof(g_overlay) - 1] = 0;
    g_overlayUntil = millis() + ms;
}

static int readBatteryPercent() {
    uint32_t sum = 0;
    int samples = 8;
    for (int i = 0; i < samples; i++) {
        sum += analogRead(BAT_ADC_PIN);
        delay(2);
    }
    float pinV = (sum / (float)samples) / 4095.0f * 3.3f;
    float batV = pinV * BAT_DIVIDER;
    int pct = (int)((batV - 3.3f) / (4.2f - 3.3f) * 100.0f);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

static void drawDisplay() {
    char title[64], artist[64];
    audioGetMetadata(title, sizeof(title), artist, sizeof(artist));

    g_display.clearBuffer();
    g_display.setFont(u8g2_font_6x10_tr);

    if (g_overlay[0] && millis() < g_overlayUntil) {
        g_display.drawStr(0, 24, g_overlay);
    } else {
        char top[96];
        snprintf(top, sizeof(top), "%s  %d%%", title, g_batteryPercent >= 0 ? g_batteryPercent : 0);
        g_display.drawStr(0, 10, top);
        g_display.drawStr(0, 22, artist);
        int w = 128;
        int filled = (int)(audioGetProgress() * (w - 4));
        g_display.drawFrame(0, 34, w, 8);
        if (filled > 0) g_display.drawBox(2, 36, filled, 4);
        char line[56];
        snprintf(line, sizeof(line), "Vol:%u  %s%s", audioGetVolume(),
                 activePlaylistName().c_str(),
                 wifiIsActive() ? "  [WiFi]" : "");
        g_display.drawStr(0, 54, line);
    }
    g_display.sendBuffer();
}

static void uiTaskFn(void*) {
    pinMode(BTN_PREV, INPUT_PULLUP);
    pinMode(BTN_NEXT, INPUT_PULLUP);
    pinMode(BTN_VOLU, INPUT_PULLUP);
    pinMode(BTN_VOLD, INPUT_PULLUP);

    Wire.begin(OLED_SDA, OLED_SCL);
    g_display.begin();
    g_display.clearBuffer();
    g_display.sendBuffer();

    pinMode(BAT_ADC_PIN, INPUT);
    g_batteryPercent = readBatteryPercent();

    BtnState btnP, btnN, btnU, btnD;

    TrackEndEvent ev{};
    uint32_t lastDraw = 0;

    for (;;) {
        if (xQueueReceive(g_endQueue, &ev, 0) == pdTRUE) {
            loggerAppend(ev.track, ev.artist, ev.playlist, ev.duration_played, ev.track_duration, ev.skipped);
        }

        if (readBtn(BTN_PREV) && readBtn(BTN_NEXT)) {
            uint32_t comboStart = millis();
            while (readBtn(BTN_PREV) && readBtn(BTN_NEXT)) {
                if (millis() - comboStart >= (uint32_t)SKIP_HOLD_MS) {
                    UiSignal s = UiSignal::WifiToggle;
                    xQueueSend(g_wifiSignal, &s, 0);
                    showOverlay("WiFi", 800);
                    while (readBtn(BTN_PREV) || readBtn(BTN_NEXT)) vTaskDelay(50);
                    break;
                }
                vTaskDelay(10);
            }
        } else if (!readBtn(BTN_PREV) && !readBtn(BTN_NEXT)) {
            if (held(BTN_NEXT, PLAYLIST_HOLD_MS)) {
                playlistNextPlaylist();
                showOverlay(activePlaylistName().c_str());
                sendAudio(AudioCmd::PlayTrack);
                while (readBtn(BTN_NEXT)) vTaskDelay(50);
            } else if (held(BTN_PREV, PLAYLIST_HOLD_MS)) {
                playlistPrevPlaylist();
                showOverlay(activePlaylistName().c_str());
                sendAudio(AudioCmd::PlayTrack);
                while (readBtn(BTN_PREV)) vTaskDelay(50);
            } else if (held(BTN_VOLU, TRACK_ADD_HOLD_MS)) {
                playlistAddCurrentTrack(audioGetCurrentFilename());
                showOverlay("Added");
                while (readBtn(BTN_VOLU)) vTaskDelay(50);
            } else if (held(BTN_VOLD, TRACK_ADD_HOLD_MS)) {
                playlistRemoveCurrentTrack();
                showOverlay("Removed");
                sendAudio(AudioCmd::PlayTrack);
                while (readBtn(BTN_VOLD)) vTaskDelay(50);
            } else {
                if (shortPress(btnP, BTN_PREV)) sendAudio(AudioCmd::Prev);
                if (shortPress(btnN, BTN_NEXT)) sendAudio(AudioCmd::Next);
                if (shortPress(btnU, BTN_VOLU)) sendAudio(AudioCmd::VolUp);
                if (shortPress(btnD, BTN_VOLD)) sendAudio(AudioCmd::VolDown);
            }
        }

        uint32_t now = millis();
        if (now - g_lastBatteryRead > 30000) {
            g_batteryPercent = readBatteryPercent();
            g_lastBatteryRead = now;
        }

        if (now - lastDraw > 200) {
            drawDisplay();
            lastDraw = now;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void uiTaskStart(QueueHandle_t audioCmdQueue, QueueHandle_t endQueue, QueueHandle_t wifiSignalQueue) {
    g_audioCmd = audioCmdQueue;
    g_endQueue = endQueue;
    g_wifiSignal = wifiSignalQueue;
    xTaskCreatePinnedToCore(uiTaskFn, "ui", UI_TASK_STACK, nullptr, UI_TASK_PRIO, nullptr, 0);
}
