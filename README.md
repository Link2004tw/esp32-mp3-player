# ESP32 Bluetooth MP3 Player

Firmware for the player described in [description.md](description.md).

## Before upload

Edit `src/config.h` and set `BT_TARGET_NAME_1` to the exact Bluetooth name of your earbuds/speaker.

## SD card layout

```
/music/           MP3 files
/playlists/       *.m3u (one filename per line)
playlog.json      created on device
```

Example `playlists/chill.m3u`:

```
lofi_beat.mp3
tame_impala.mp3
```

## Build

```bash
pio run -t upload
pio device monitor -b 115200
```

## Controls

| Input | Action |
|-------|--------|
| PREV / NEXT (short) | Previous / next track |
| VOL+ / VOL− (short) | Volume |
| Hold NEXT / PREV 1s | Next / previous playlist |
| Hold VOL+ / VOL− 1s | Add / remove track from playlist |
| Hold PREV + NEXT 2s | Toggle WiFi web UI |

## Web UI

When WiFi is on, connect to the `ESP32Player` network (password: `12345678`) and open `192.168.4.1` in your browser.

## Analysis (PC)

```bash
pip install -r analysis/requirements.txt
curl http://<device-ip>/log -o playlog.json
python analysis/recommend.py playlog.json path/to/music
```
