#pragma once

// --- WiFi (AP mode — connect to ESP32 directly) ---
#define AP_SSID "ESP32Player"
#define AP_PASSWORD "12345678"

// Bluetooth sink name(s) to connect to (comma-separated in BT_TARGET_NAMES)
#ifndef BT_TARGET_NAME_1
#define BT_TARGET_NAME_1 "Your Earbuds"
#endif

// --- SD (SPI) ---
#define SD_CS 5
#define SD_MOSI 23
#define SD_MISO 19
#define SD_SCK 18

// --- OLED (I2C) ---
#define OLED_SDA 21
#define OLED_SCL 22

// --- Buttons (active LOW) ---
#define BTN_PREV 32
#define BTN_NEXT 33
#define BTN_VOLU 25
#define BTN_VOLD 26

// Battery ADC via voltage divider (2 × 100kΩ = 2:1)
#define BAT_ADC_PIN 34
#define BAT_DIVIDER 2.0f

// Dummy I2S pins (not wired — audio goes to BT via audio_process_i2s)
#define I2S_BCLK 27
#define I2S_LRC 14
#define I2S_DOUT 12

// --- Paths on SD ---
#define MUSIC_DIR "/music"
#define PLAYLIST_DIR "/playlists"
#define PLAYLOG_PATH "/playlog.json"

// --- Timing ---
#define DEBOUNCE_MS 50
#define SKIP_HOLD_MS 2000
#define PLAYLIST_HOLD_MS 1000
#define TRACK_ADD_HOLD_MS 1000
#define FULL_LISTEN_THRESH 0.80f
#define WIFI_TIMEOUT_MS 300000

// --- Tasks ---
#define AUDIO_TASK_STACK 8192
#define UI_TASK_STACK 4096
#define WIFI_TASK_STACK 8192
#define AUDIO_TASK_PRIO 5
#define UI_TASK_PRIO 3
#define WIFI_TASK_PRIO 2

// PCM ring buffer for A2DP (~1 s stereo 16-bit @ 44.1kHz)
#define PCM_RING_BYTES (44100 * 2 * 2)
