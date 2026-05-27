#include "wifi_task.h"
#include "config.h"
#include "logger.h"
#include "playlist.h"
#include "sd_storage.h"
#include "web_ui.h"

#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <WiFi.h>

static AsyncWebServer g_server(80);
static QueueHandle_t g_signalQueue = nullptr;
static QueueHandle_t g_audioCmdQueue = nullptr;
static bool g_wifiOn = false;
static uint32_t g_lastActivity = 0;

static void touchActivity() { g_lastActivity = millis(); }

static String jsonTracks() {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (auto& f : sdListMp3()) arr.add(f);
    String out;
    serializeJson(doc, out);
    return out;
}

static String jsonPlaylists() {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (auto& n : playlistNames()) arr.add(n);
    String out;
    serializeJson(doc, out);
    return out;
}

static void setupRoutes() {
    g_server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
        touchActivity();
        req->send(200, "text/html", WEB_INDEX_HTML);
    });

    g_server.on("/tracks", HTTP_GET, [](AsyncWebServerRequest* req) {
        touchActivity();
        req->send(200, "application/json", jsonTracks());
    });

    g_server.on("/upload", HTTP_GET, [](AsyncWebServerRequest* req) {
        touchActivity();
        req->send(200, "text/html", WEB_UPLOAD_HTML);
    });

    g_server.on(
        "/upload", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            touchActivity();
            req->send(200, "text/plain", "OK");
        },
        [](AsyncWebServerRequest* req, String filename, size_t index, uint8_t* data, size_t len, bool final) {
            touchActivity();
            static File uploadFile;
            if (!index) {
                if (filename.isEmpty()) filename = "upload.mp3";
                if (!filename.endsWith(".mp3")) filename += ".mp3";
                String path = String(MUSIC_DIR "/") + filename;
                uploadFile = SD.open(path, FILE_WRITE);
            }
            if (uploadFile && len) uploadFile.write(data, len);
            if (final && uploadFile) {
                uploadFile.close();
                Serial.printf("[wifi] uploaded %s\n", filename.c_str());
            }
        });

    g_server.on("/log", HTTP_GET, [](AsyncWebServerRequest* req) {
        touchActivity();
        req->send(SD, loggerPath(), "application/json");
    });

    g_server.on("/playlists", HTTP_GET, [](AsyncWebServerRequest* req) {
        touchActivity();
        req->send(200, "application/json", jsonPlaylists());
    });

    g_server.on("/playlists/:name", HTTP_GET, [](AsyncWebServerRequest* req) {
        touchActivity();
        String name = req->pathArg(0);
        playlistLoadByName(name.c_str());
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        for (auto& t : activeTracks()) arr.add(t);
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    g_server.on(
        "/playlists/:name", HTTP_POST,
        [](AsyncWebServerRequest* req) {
            touchActivity();
            /* response sent from body handler */
        },
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len, size_t index, size_t total) {
            touchActivity();
            static String body;
            if (index == 0) body = "";
            body.concat((const char*)data, len);
            if (index + len < total) return;

            String name = req->pathArg(0);
            JsonDocument doc;
            if (deserializeJson(doc, body)) {
                req->send(400, "text/plain", "bad json");
                return;
            }
            std::vector<std::string> tracks;
            for (JsonVariant v : doc.as<JsonArray>()) tracks.push_back(v.as<String>().c_str());
            playlistSave(name.c_str(), tracks);
            req->send(200, "text/plain", "OK");
        });

    g_server.on("/playlists/:name", HTTP_DELETE, [](AsyncWebServerRequest* req) {
        touchActivity();
        playlistDelete(req->pathArg(0).c_str());
        req->send(200, "text/plain", "OK");
    });

    g_server.onNotFound([](AsyncWebServerRequest* req) { req->send(404, "text/plain", "Not found"); });
}

static void wifiStart() {
    AudioCommand cmd{AudioCmd::BtSuspend};
    xQueueSend(g_audioCmdQueue, &cmd, portMAX_DELAY);
    delay(200);

    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.print("[wifi] AP IP: ");
    Serial.println(WiFi.softAPIP());
    setupRoutes();
    g_server.begin();
    g_lastActivity = millis();
    g_wifiOn = true;
}

static void wifiStop() {
    g_server.end();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    g_wifiOn = false;
    Serial.println("[wifi] off");

    AudioCommand cmd{AudioCmd::BtResume};
    xQueueSend(g_audioCmdQueue, &cmd, portMAX_DELAY);
}

static void wifiTaskFn(void*) {
    UiSignal sig{};
    for (;;) {
        if (g_wifiOn && millis() - g_lastActivity > WIFI_TIMEOUT_MS) wifiStop();

        if (xQueueReceive(g_signalQueue, &sig, pdMS_TO_TICKS(500)) == pdTRUE) {
            if (g_wifiOn) wifiStop();
            else wifiStart();
        }
    }
}

bool wifiIsActive() { return g_wifiOn; }

void wifiTaskStart(QueueHandle_t signalQueue, QueueHandle_t audioCmdQueue) {
    g_signalQueue = signalQueue;
    g_audioCmdQueue = audioCmdQueue;
    xTaskCreatePinnedToCore(wifiTaskFn, "wifi", WIFI_TASK_STACK, nullptr, WIFI_TASK_PRIO, nullptr, 0);
}
