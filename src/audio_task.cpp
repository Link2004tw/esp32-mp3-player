#include <optional>

#include "audio_task.h"
#include "config.h"
#include "playlist.h"
#include "sd_storage.h"

#include <Audio.h>
#include <BluetoothA2DPSource.h>
#include <freertos/ringbuf.h>

#include <vector>

static Audio g_audio;
static BluetoothA2DPSource g_a2dp;
static RingbufHandle_t g_pcmRing = nullptr;
static QueueHandle_t g_cmdQueue = nullptr;
static QueueHandle_t g_endQueue = nullptr;

static volatile bool g_eof = false;
static volatile bool g_btSuspended = false;
static char g_title[64] = "";
static char g_artist[64] = "";
static char g_filename[64] = "";
static portMUX_TYPE g_metaMux = portMUX_INITIALIZER_UNLOCKED;
static const char* g_btTarget = BT_TARGET_NAME_1;

static int32_t a2dpDataCallback(uint8_t* data, int32_t len) {
    if (!g_pcmRing || len <= 0) return 0;
    size_t total = 0;
    while (total < (size_t)len) {
        size_t item_size = 0;
        void* item = xRingbufferReceiveUpTo(g_pcmRing, &item_size, pdMS_TO_TICKS(10),
                                            (size_t)len - total);
        if (!item || item_size == 0) break;
        memcpy(data + total, item, item_size);
        vRingbufferReturnItem(g_pcmRing, item);
        total += item_size;
    }
    if (total < (size_t)len) memset(data + total, 0, (size_t)len - total);
    return len;
}

void audio_process_i2s(int32_t* outBuff, int16_t validSamples, bool* continueI2S) {
    if (!g_pcmRing || validSamples <= 0) {
        *continueI2S = false;
        return;
    }
    size_t bytes = (size_t)validSamples * 2 * sizeof(int16_t);
    int16_t* pcm = reinterpret_cast<int16_t*>(outBuff);
    xRingbufferSend(g_pcmRing, pcm, bytes, pdMS_TO_TICKS(2));
    *continueI2S = false;
}

static void myAudioInfo(Audio::msg_t m) {
    switch (m.e) {
        case Audio::evt_id3data:
            if (strncmp(m.msg, "Artist:", 7) == 0) {
                portENTER_CRITICAL(&g_metaMux);
                strncpy(g_artist, m.msg + 8, sizeof(g_artist) - 1);
                g_artist[sizeof(g_artist) - 1] = 0;
                portEXIT_CRITICAL(&g_metaMux);
            } else if (strncmp(m.msg, "Title:", 6) == 0) {
                portENTER_CRITICAL(&g_metaMux);
                strncpy(g_title, m.msg + 7, sizeof(g_title) - 1);
                g_title[sizeof(g_title) - 1] = 0;
                portEXIT_CRITICAL(&g_metaMux);
            }
            break;
        case Audio::evt_eof:
            g_eof = true;
            break;
        default:
            break;
    }
}

static void clearMeta() {
    portENTER_CRITICAL(&g_metaMux);
    g_title[0] = 0;
    g_artist[0] = 0;
    portEXIT_CRITICAL(&g_metaMux);
}

static void sendEndEvent(bool skipped) {
    if (!g_endQueue) return;
    TrackEndEvent ev{};
    portENTER_CRITICAL(&g_metaMux);
    strncpy(ev.track, g_filename, sizeof(ev.track) - 1);
    strncpy(ev.artist, g_artist, sizeof(ev.artist) - 1);
    portEXIT_CRITICAL(&g_metaMux);
    strncpy(ev.playlist, activePlaylistName().c_str(), sizeof(ev.playlist) - 1);
    ev.duration_played = g_audio.getAudioFilePosition();
    ev.track_duration = g_audio.getAudioFileDuration();
    if (ev.track_duration == 0) ev.track_duration = 1;
    ev.skipped = skipped;
    xQueueSend(g_endQueue, &ev, 0);
}

static void drainRing() {
    if (!g_pcmRing) return;
    size_t sz = 0;
    void* item = nullptr;
    while ((item = xRingbufferReceive(g_pcmRing, &sz, 0)) != nullptr) {
        vRingbufferReturnItem(g_pcmRing, item);
    }
}

static bool openTrack(const std::string& path, const std::string& filename) {
    clearMeta();
    strncpy(g_filename, filename.c_str(), sizeof(g_filename) - 1);
    if (!g_filename[0]) {
        size_t slash = path.find_last_of('/');
        if (slash != std::string::npos) strncpy(g_filename, path.c_str() + slash + 1, sizeof(g_filename) - 1);
    }
    g_eof = false;
    g_audio.stopSong();
    drainRing();
    bool ok = g_audio.connecttoFS(sdFS(), path.c_str());
    Serial.printf("[audio] play %s -> %s\n", path.c_str(), ok ? "ok" : "fail");
    return ok;
}

bool audioPlayCurrent() {
    std::string path, file;
    if (!playlistCurrent(path, file)) {
        auto mp3s = sdListMp3();
        if (mp3s.empty()) return false;
        path = std::string(MUSIC_DIR "/") + mp3s[0];
        file = mp3s[0];
    }
    return openTrack(path, file);
}

void audioGetMetadata(char* title, size_t titleLen, char* artist, size_t artistLen) {
    portENTER_CRITICAL(&g_metaMux);
    strncpy(title, g_title[0] ? g_title : g_filename, titleLen - 1);
    strncpy(artist, g_artist, artistLen - 1);
    portEXIT_CRITICAL(&g_metaMux);
    title[titleLen - 1] = 0;
    artist[artistLen - 1] = 0;
}

float audioGetProgress() {
    uint32_t dur = g_audio.getAudioFileDuration();
    if (!dur) return 0.f;
    return (float)g_audio.getAudioFilePosition() / (float)dur;
}

uint8_t audioGetVolume() { return g_audio.getVolume(); }
uint32_t audioGetTrackDuration() { return g_audio.getAudioFileDuration(); }
uint32_t audioGetElapsed() { return g_audio.getAudioFilePosition(); }
const char* audioGetCurrentFilename() { return g_filename; }

static void handleCommand(const AudioCommand& cmd) {
    switch (cmd.cmd) {
        case AudioCmd::Next: {
            sendEndEvent(true);
            std::string path, file;
            if (playlistNextTrack(path, file)) openTrack(path, file);
            break;
        }
        case AudioCmd::Prev: {
            sendEndEvent(true);
            std::string path, file;
            if (playlistPrevTrack(path, file)) openTrack(path, file);
            break;
        }
        case AudioCmd::VolUp: {
            uint8_t v = g_audio.getVolume();
            if (v < g_audio.getVolumeSteps()) g_audio.setVolume(v + 1);
            break;
        }
        case AudioCmd::VolDown: {
            uint8_t v = g_audio.getVolume();
            if (v > 0) g_audio.setVolume(v - 1);
            break;
        }
        case AudioCmd::PlayTrack:
            audioPlayCurrent();
            break;
        case AudioCmd::Stop:
            sendEndEvent(true);
            g_audio.stopSong();
            break;
        case AudioCmd::BtSuspend:
            if (!g_btSuspended) {
                g_btSuspended = true;
                sendEndEvent(false);
                g_audio.stopSong();
                drainRing();
                btStop();
                g_a2dp.set_data_callback([](uint8_t*, int32_t) -> int32_t { return 0; });
                Serial.println("[audio] BT suspended for WiFi");
            }
            break;
        case AudioCmd::BtResume:
            if (g_btSuspended) {
                g_btSuspended = false;
                btStart();
                delay(500);
                g_a2dp.set_data_callback(a2dpDataCallback);
                g_a2dp.start(std::vector<const char*>{g_btTarget});
                delay(1000);
                audioPlayCurrent();
                Serial.println("[audio] BT resumed after WiFi");
            }
            break;
    }
}

static void audioTaskFn(void*) {
    g_pcmRing = xRingbufferCreate(PCM_RING_BYTES, RINGBUF_TYPE_BYTEBUF);
    Audio::audio_info_callback = myAudioInfo;
    g_audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
    g_audio.setVolume(12);
    g_audio.setOutputSampleRate(Audio::SR_44100);

    g_a2dp.set_data_callback(a2dpDataCallback);
    g_a2dp.start(std::vector<const char*>{g_btTarget});

    audioPlayCurrent();

    AudioCommand cmd{};
    for (;;) {
        while (xQueueReceive(g_cmdQueue, &cmd, 0) == pdTRUE) handleCommand(cmd);
        g_audio.loop();
        if (g_eof) {
            g_eof = false;
            sendEndEvent(false);
            std::string path, file;
            if (playlistNextTrack(path, file)) openTrack(path, file);
        }
        vTaskDelay(1);
    }
}

void audioTaskStart(QueueHandle_t cmdQueue, QueueHandle_t endQueue) {
    g_cmdQueue = cmdQueue;
    g_endQueue = endQueue;
    xTaskCreatePinnedToCore(audioTaskFn, "audio", AUDIO_TASK_STACK, nullptr, AUDIO_TASK_PRIO, nullptr, 1);
}
