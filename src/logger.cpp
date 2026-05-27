#include "logger.h"
#include "config.h"
#include "sd_storage.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <time.h>

static bool g_ok = false;

bool loggerInit() {
    g_ok = sdExists(PLAYLOG_PATH);
    if (!g_ok) {
        const char* empty = "[]";
        g_ok = sdWriteFile(PLAYLOG_PATH, (const uint8_t*)empty, 2);
    }
    return g_ok;
}

const char* loggerPath() { return PLAYLOG_PATH; }

static void isoNow(char* buf, size_t len) {
    time_t now = time(nullptr);
    if (now < 100000) {
        snprintf(buf, len, "1970-01-01T00:00:00");
        return;
    }
    struct tm t;
    gmtime_r(&now, &t);
    strftime(buf, len, "%Y-%m-%dT%H:%M:%S", &t);
}

bool loggerAppend(const char* track, const char* artist, const char* playlist,
                  uint32_t duration_played, uint32_t track_duration, bool skipped) {
    std::string raw;
    if (!sdReadFile(PLAYLOG_PATH, raw)) raw = "[]";

    JsonDocument doc;
    if (deserializeJson(doc, raw)) {
        doc.clear();
        doc.to<JsonArray>();
    }
    if (!doc.is<JsonArray>()) doc.to<JsonArray>();

    JsonArray arr = doc.as<JsonArray>();
    JsonObject e = arr.add<JsonObject>();
    e["track"] = track ? track : "";
    e["artist"] = artist ? artist : "";
    e["playlist"] = playlist ? playlist : "";
    char ts[32];
    isoNow(ts, sizeof(ts));
    e["started"] = ts;
    e["duration_played"] = duration_played;
    e["track_duration"] = track_duration;
    float depth = track_duration ? (float)duration_played / (float)track_duration : 0.f;
    e["full_listen"] = (!skipped && depth >= FULL_LISTEN_THRESH);
    e["skipped"] = skipped;

    std::string out;
    serializeJson(doc, out);
    return sdWriteFile(PLAYLOG_PATH, (const uint8_t*)out.data(), out.size());
}
