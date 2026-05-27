# ESP32 Bluetooth MP3 Player

A DIY wireless music player built around the classic ESP32-WROOM-32. Streams MP3s from an SD card to Bluetooth earbuds over A2DP, displays track info on an OLED screen, supports playlists in standard M3U format, logs listening history to JSON, and exposes a WiFi web interface for uploading songs, managing playlists, and downloading play logs for analysis.

---

## Hardware

| Part                       | Purpose              | Notes                                             |
| -------------------------- | -------------------- | ------------------------------------------------- |
| ESP32-WROOM-32 DevKit      | Brain                | Bluetooth Classic + WiFi, dual-core               |
| MicroSD card module (SPI)  | Music storage        | Cheap blue SPI module                             |
| MicroSD card               | MP3 files + play log | Any capacity, 2GB is plenty                       |
| SSD1306 0.96" OLED         | Display              | I2C, 128×64 px                                    |
| 4× momentary push buttons  | Controls             | Uses ESP32 internal pull-ups, no resistors needed |
| TP4056 charging module     | LiPo charging        |                                                   |
| 18650 LiPo cell            | Battery              |                                                   |
| Slide switch               | Power on/off         | Between battery and TP4056 OUT+                   |
| Proto board + jumper wires | Assembly             |                                                   |

---

## Wiring

| Component    | Signal | ESP32 Pin                       |
| ------------ | ------ | ------------------------------- |
| SD module    | MOSI   | GPIO 23                         |
| SD module    | MISO   | GPIO 19                         |
| SD module    | SCK    | GPIO 18                         |
| SD module    | CS     | GPIO 5                          |
| OLED         | SDA    | GPIO 21                         |
| OLED         | SCL    | GPIO 22                         |
| Button PREV  | Signal | GPIO 32                         |
| Button NEXT  | Signal | GPIO 33                         |
| Button VOL+  | Signal | GPIO 25                         |
| Button VOL−  | Signal | GPIO 26                         |
| TP4056 OUT+  | Power  | VIN                             |
| Slide switch | —      | Between battery and TP4056 OUT+ |

All buttons wired between GPIO pin and GND. Pull-ups enabled in firmware via `INPUT_PULLUP`.

---

## Framework & Libraries

**Arduino framework inside PlatformIO.**

Chosen because all required libraries have first-class Arduino support, the project structure is clean and reproducible, and PlatformIO handles dependency management well for a project this size.

### `platformio.ini`

```ini
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
    pschatzmann/ESP32-A2DP
    schreibfaul1/ESP32-audioI2S
    olikraus/U8g2
    bblanchon/ArduinoJson
    me-no-dev/ESPAsyncWebServer
    me-no-dev/AsyncTCP
```

| Library             | Role                                                   |
| ------------------- | ------------------------------------------------------ |
| `ESP32-A2DP`        | Bluetooth Classic A2DP source — streams PCM to earbuds |
| `esp32-audioI2S`    | Software MP3 decoder — reads file from SD, outputs PCM |
| `U8g2`              | OLED driver — page buffer mode, low RAM usage          |
| `ArduinoJson`       | Read/write `playlog.json` on SD                        |
| `ESPAsyncWebServer` | WiFi web server — song upload + log download           |
| `AsyncTCP`          | Required by ESPAsyncWebServer                          |

---

## Audio Pipeline

No external DAC or decoder chip is needed. Audio is fully software-driven and wireless.

```
SD card
  └─ esp32-audioI2S (MP3 decode → raw PCM frames)
       └─ ESP32-A2DP (PCM → SBC encode → Bluetooth Classic)
            └─ Earbuds (A2DP sink)
```

The ESP32-A2DP library exposes a callback that is called whenever the Bluetooth stack needs more audio data. The audio task fills this callback by feeding decoded PCM samples from `esp32-audioI2S`.

---

## Playlists

Playlists are stored as standard `.m3u` files in a `/playlists/` folder on the SD card. Each file is plain text — one MP3 filename per line.

### File structure on SD

```
/music/
  bohemian_rhapsody.mp3
  stairway_to_heaven.mp3
  lofi_beat.mp3
  tame_impala.mp3

/playlists/
  chill.m3u
  workout.m3u
  favorites.m3u
```

### M3U format

```
# chill.m3u
lofi_beat.mp3
tame_impala.mp3
glass_animals.mp3
```

### On-device controls

| Action       | Result                                    |
| ------------ | ----------------------------------------- |
| Hold NEXT 1s | Cycle to next playlist                    |
| Hold PREV 1s | Cycle to previous playlist                |
| Hold VOL+ 1s | Add current track to active playlist      |
| Hold VOL− 1s | Remove current track from active playlist |

OLED briefly shows the playlist name when switching, then returns to track info.

### Via WiFi web UI

The web interface includes a playlist manager where you can:

- Create and delete playlists
- Drag tracks into playlists
- Reorder tracks within a playlist
- Save changes — the ESP32 writes the updated `.m3u` file to SD directly

### In the play log

Each log entry includes a `"playlist"` field so the Python pipeline can analyze which playlists you actually listen to vs ignore.

```json
{
  "track": "lofi_beat.mp3",
  "artist": "ChilledCow",
  "playlist": "chill",
  "started": "2026-05-26T14:32:00",
  "duration_played": 187,
  "track_duration": 210,
  "full_listen": true,
  "skipped": false
}
```

Three FreeRTOS tasks run in parallel across both cores.

### Task 1 — Audio (Core 1, high priority)

- Opens the current MP3 file from SD
- Decodes chunks continuously via `esp32-audioI2S`
- Feeds raw PCM frames into the A2DP data callback
- Listens on a FreeRTOS queue for commands from the UI task (next, prev, vol+, vol−, playlist switch)
- Tracks elapsed play time per track
- Advances through the current playlist on track end

### Task 2 — UI (Core 0, normal priority)

- Polls all 4 buttons with software debounce (50ms)
- Detects short press vs long hold (1s) for playlist controls
- Detects hold combo: PREV + NEXT held 2s → triggers WiFi task
- Updates OLED on every track change: track name, artist (from ID3 tag), progress bar, volume level, active playlist name
- On track end or skip: appends a play event to `playlog.json` on SD including playlist field

### Task 3 — WiFi (Core 0, sleeps until triggered)

- Wakes on signal from UI task
- Connects to home WiFi (credentials in `config.h`) or falls back to AP mode (`ESP32Player` / `12345678`)
- Starts `ESPAsyncWebServer` on port 80
- Shuts down after 5 minutes of inactivity or on button combo press again

---

## WiFi Web Interface

Activated by holding PREV + NEXT for 2 seconds. Access from any browser on the same network.

| Endpoint           | Method | Description                                                                    |
| ------------------ | ------ | ------------------------------------------------------------------------------ |
| `/`                | GET    | Simple web UI — track list, playlist manager, upload form, log download button |
| `/tracks`          | GET    | JSON array of all MP3 filenames on SD                                          |
| `/upload`          | GET    | HTML page with file picker                                                     |
| `/upload`          | POST   | Receives MP3 file, writes directly to SD card root                             |
| `/log`             | GET    | Downloads `playlog.json` as a file attachment                                  |
| `/playlists`       | GET    | JSON array of all playlist names                                               |
| `/playlists/:name` | GET    | JSON array of tracks in a playlist                                             |
| `/playlists/:name` | POST   | Create or overwrite a playlist with a track list                               |
| `/playlists/:name` | DELETE | Delete a playlist                                                              |

The web UI is served as a self-contained HTML string from flash — no external dependencies, works offline. From your laptop you can also use curl:

```bash
# Download play log
curl http://esp32.local/log -o playlog.json

# Upload a song
curl -X POST http://esp32.local/upload -F "file=@mysong.mp3"

# List tracks
curl http://esp32.local/tracks
```

---

## Play Log Format

`playlog.json` lives on the SD card root. Each entry is appended when a track ends naturally or is skipped.

```json
[
  {
    "track": "bohemian_rhapsody.mp3",
    "artist": "Queen",
    "playlist": "favorites",
    "started": "2026-05-26T14:32:00",
    "duration_played": 187,
    "track_duration": 354,
    "full_listen": true,
    "skipped": false
  },
  {
    "track": "stairway_to_heaven.mp3",
    "artist": "Led Zeppelin",
    "playlist": "favorites",
    "started": "2026-05-26T14:38:00",
    "duration_played": 42,
    "track_duration": 482,
    "full_listen": false,
    "skipped": true
  }
]
```

`full_listen` is `true` if more than 80% of the track was played. `duration_played` and `track_duration` are in seconds.

---

## Python Analysis Pipeline

Run on your laptop after downloading the log.

### Dependencies

```bash
pip install librosa numpy scikit-learn pandas rich
```

### Step 1 — Parse the log

```python
import json
import pandas as pd

log = json.load(open("playlog.json"))
df = pd.DataFrame(log)

# Listen score: weighted combination of play count and listen depth
df["listen_depth"] = df["duration_played"] / df["track_duration"]
scores = (
    df.groupby("track")
    .agg(
        play_count=("track", "count"),
        avg_depth=("listen_depth", "mean"),
        skip_rate=("skipped", "mean"),
    )
    .reset_index()
)
scores["score"] = scores["play_count"] * scores["avg_depth"] * (1 - scores["skip_rate"])

# Playlist engagement analysis
playlist_stats = (
    df.groupby("playlist")
    .agg(
        total_plays=("track", "count"),
        avg_depth=("listen_depth", "mean"),
        skip_rate=("skipped", "mean"),
    )
    .reset_index()
    .sort_values("avg_depth", ascending=False)
)
print(playlist_stats)
```

### Step 2 — Extract audio features

```python
import librosa
import numpy as np

def extract_features(path):
    y, sr = librosa.load(path, duration=60)  # first 60s is enough
    return {
        "tempo": librosa.beat.tempo(y=y, sr=sr)[0],
        "energy": float(np.mean(librosa.feature.rms(y=y))),
        "spectral_centroid": float(np.mean(librosa.feature.spectral_centroid(y=y, sr=sr))),
        "mfcc": librosa.feature.mfcc(y=y, sr=sr, n_mfcc=13).mean(axis=1).tolist(),
    }
```

### Step 3 — Recommend

```python
from sklearn.metrics.pairwise import cosine_similarity
import numpy as np

# Build feature matrix from your liked tracks (score above threshold)
liked = scores[scores["score"] > scores["score"].median()]["track"].tolist()
all_tracks = [f for f in os.listdir("music/") if f.endswith(".mp3")]
unheard = [t for t in all_tracks if t not in scores["track"].values]

liked_features = np.array([extract_features(f"music/{t}")["mfcc"] for t in liked])
unheard_features = np.array([extract_features(f"music/{t}")["mfcc"] for t in unheard])

similarity = cosine_similarity(unheard_features, liked_features).mean(axis=1)
recommendations = sorted(zip(unheard, similarity), key=lambda x: -x[1])

print("Recommended tracks:")
for track, score in recommendations[:5]:
    print(f"  {track}  (similarity: {score:.2f})")
```

### Optional — LLM recommendations via Ollama

```python
import requests, json

summary = scores.sort_values("score", ascending=False).head(10).to_string()

response = requests.post("http://localhost:11434/api/generate", json={
    "model": "qwen3:8b",
    "prompt": f"""Here are my top listened tracks based on play count and listen depth:

{summary}

Based on this listening pattern, describe my music taste in 2 sentences,
then suggest 5 tracks or artists I might enjoy that aren't in this list.
Be specific.""",
    "stream": False
})

print(response.json()["response"])
```

---

## Build Order

Follow this sequence — each step is independently testable before moving on.

1. **SD card** — init SD, list MP3 filenames over Serial, verify file read works
2. **Audio + Bluetooth** — pair earbuds, stream one hardcoded track, confirm sound quality
3. **Buttons** — prev/next/vol working, track changes cleanly, debounce verified
4. **OLED** — display track name and progress bar, updates on track change
5. **Playlists** — read M3U files, cycle playlists with button hold, add/remove tracks
6. **Logging** — write and append to `playlog.json` with playlist field, verify JSON integrity
7. **WiFi server** — serve log download, upload, and playlist manager endpoints
8. **Python pipeline** — parse log, playlist stats, extract features, generate recommendations

---

## File Structure

```
esp32-mp3-player/
├── platformio.ini
├── src/
│   ├── main.cpp
│   ├── audio_task.cpp / .h
│   ├── ui_task.cpp / .h
│   ├── wifi_task.cpp / .h
│   ├── logger.cpp / .h          # playlog.json read/write
│   ├── playlist.cpp / .h        # M3U read/write/cycle
│   └── config.h                 # WiFi credentials, pin definitions
├── data/                        # LittleFS files (web UI HTML)
└── analysis/
    ├── recommend.py
    └── requirements.txt
```

**SD card layout:**

```
/music/           ← all MP3 files
/playlists/       ← .m3u playlist files
playlog.json      ← listening history
```

---

## Configuration (`config.h`)

```cpp
// WiFi
#define WIFI_SSID     "YourNetwork"
#define WIFI_PASSWORD "YourPassword"
#define AP_SSID       "ESP32Player"
#define AP_PASSWORD   "12345678"

// Pins
#define SD_CS     5
#define SD_MOSI   23
#define SD_MISO   19
#define SD_SCK    18
#define OLED_SDA  21
#define OLED_SCL  22
#define BTN_PREV  32
#define BTN_NEXT  33
#define BTN_VOLU  25
#define BTN_VOLD  26

// Playback
#define SKIP_HOLD_MS        2000   // ms to hold prev+next to trigger WiFi
#define PLAYLIST_HOLD_MS    1000   // ms to hold next/prev to cycle playlist
#define TRACK_ADD_HOLD_MS   1000   // ms to hold vol+ to add track to playlist
#define FULL_LISTEN_THRESH  0.80f  // fraction of track = full listen
#define WIFI_TIMEOUT_MS     300000 // 5 min auto WiFi shutdown
```
