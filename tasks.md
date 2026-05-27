# Tasks

See [description.md](description.md). Implementation is in `src/`. Check off items as you verify on hardware.

## 1. Project setup

- [ ] `platformio.ini` — verify all lib_deps resolve
- [x] `src/config.h` — set `BT_TARGET_NAME_1` to earbud name
- [ ] Flash firmware: `pio run -t upload`
- [ ] `pio device monitor -b 115200` — confirm boot log

## 2. SD card

- [ ] SD card initialised over SPI (CS=GPIO5)
- [ ] `/music/` directory scanned, filenames printed over Serial
- [ ] File read works — open and dump first 512 bytes of a known MP3
- [ ] Handle missing SD card gracefully (error message, no crash)

## 3. Audio + Bluetooth

- [ ] ESP32 pairs with earbuds/speaker (name from `BT_TARGET_NAME_1`)
- [ ] A2DP connection established (log confirms sink connected)
- [ ] One hardcoded `.mp3` plays from SD through to the earbuds
- [ ] Track end detected — silence or next track starts
- [ ] Volume control via `esp_a2d_sink_set_volume()` or A2DP command

## 4. Buttons

- [ ] All 4 buttons read on correct pins (32, 33, 25, 26) with `INPUT_PULLUP`
- [ ] Software debounce 50 ms — no false triggers
- [ ] Short press PREV → previous track
- [ ] Short press NEXT → next track
- [ ] Short press VOL+ → volume up
- [ ] Short press VOL− → volume down

## 5. OLED display (U8g2)

- [ ] Display initialises (I2C, 128×64, SSD1306)
- [ ] Shows current track name and artist (from ID3 tag)
- [ ] Progress bar updates every ~1 s during playback
- [ ] Volume level indicator
- [ ] Active playlist name shown briefly when switching
- [x] WiFi status indicator (shows `[WiFi]` on status line when AP is active)
- [x] Battery percentage display (top-right corner, updated every 30s)

## 6. Playlists

- [ ] `/playlists/*.m3u` files parsed — one filename per line
- [ ] Hold NEXT 1 s → cycle to next playlist (OLED shows name)
- [ ] Hold PREV 1 s → cycle to previous playlist
- [ ] Hold VOL+ 1 s → add current track to active playlist (write `.m3u`)
- [ ] Hold VOL− 1 s → remove current track from active playlist (rewrite `.m3u`)
- [ ] Tracks loop back to start when playlist ends

## 7. Play logging

- [ ] `playlog.json` created on SD root if absent
- [ ] Entry appended on track end (fields: track, artist, playlist, started, duration_played, track_duration, full_listen, skipped)
- [ ] Entry appended on skip (skipped=true)
- [ ] full_listen=true when >80 % of track played
- [ ] JSON file stays valid after multiple appends (no truncation)

## 8. WiFi web interface

- [x] Hold PREV+NEXT 2 s triggers WiFi task
- [x] AP-only mode — ESP32 starts as `ESP32Player` / `12345678`, no STA config needed
- [x] Bluetooth suspended while WiFi active, resumes on WiFi off (mutually exclusive)
- [ ] Serial prints IP address
- [ ] `GET /` serves web UI HTML
- [ ] `GET /tracks` returns JSON array of MP3 filenames
- [ ] `GET /playlists` returns JSON array of playlist names
- [ ] `GET /playlists/:name` returns JSON array of tracks in playlist
- [ ] `POST /playlists/:name` creates/overwrites a playlist
- [ ] `DELETE /playlists/:name` deletes a playlist
- [ ] `POST /upload` accepts MP3 file, writes to `/music/`
- [ ] `GET /log` downloads `playlog.json`
- [ ] WiFi auto-shuts down after 5 min inactivity
- [ ] Hold PREV+NEXT again (or combo) shuts WiFi down early

## 9. Python analysis pipeline

- [ ] `pip install -r analysis/requirements.txt`
- [ ] `curl http://<device-ip>/log -o playlog.json` — log downloaded
- [ ] `analysis/recommend.py` parses log and prints per-track scores
- [ ] Audio features extract correctly (tempo, energy, spectral centroid, MFCC)
- [ ] Cosine-similarity recommendation returns plausible unheard tracks

## 10. Hardware assembly

- [ ] All components wired per pin table (SD, OLED, buttons, TP4056, switch)
- [ ] Power path: battery → switch → TP4056 → ESP32 VIN
- [ ] Buttons between GPIO and GND (internal pull-ups enabled)
- [ ] OLED I2C pull-up resistors OK (4.7 kΩ on SDA/SCL if not on module)
- [ ] SD module voltage matched (3.3 V — no 5 V on signal lines)
- [ ] Enclosure fits all components, buttons accessible
- [ ] Battery voltage divider wired: Battery+ → 100kΩ → GPIO 34 → 100kΩ → GND

## 11. Future enhancements

### UI / Display

- [ ] Screen auto-off — turn OLED off after 30 s idle, wake on any button press (saves battery)
- [ ] Shuffle / repeat mode indicator on display
- [ ] Track position shown as `1:23 / 3:45` instead of just progress bar
- [ ] Battery calibration using ESP32's `analogReadMilliVolts()` or `esp_adc_cal` for accurate voltage

### Audio / Playback

- [ ] Shuffle mode — random track order
- [ ] Repeat modes — repeat one, repeat all, repeat playlist
- [ ] Hold PREV briefly jumps to start of current track instead of previous track

### Web UI

- [ ] Now-playing page — see current track, progress, volume from browser
- [ ] Volume control from web UI
- [ ] Battery level visible in web UI

### Power / Hardware

- [ ] Deep sleep mode when idle for extended periods
- [ ] Low-battery warning on OLED when under 10 %
- [ ] Auto-shutdown at critically low battery to protect LiPo
- [ ] Power path: battery → switch → TP4056 → ESP32 VIN
- [ ] Buttons between GPIO and GND (internal pull-ups enabled)
- [ ] OLED I2C pull-up resistors OK (4.7 kΩ on SDA/SCL if not on module)
- [ ] SD module voltage matched (3.3 V — no 5 V on signal lines)
- [ ] Enclosure fits all components, buttons accessible
