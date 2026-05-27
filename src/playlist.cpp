#include "playlist.h"
#include "config.h"
#include "sd_storage.h"

#include <Arduino.h>
#include <algorithm>

static std::vector<std::string> g_names;
static std::vector<std::string> g_tracks;
static std::string g_active;
static int g_index = 0;

static std::string playlistPath(const std::string& name) {
    std::string p = PLAYLIST_DIR "/";
    p += name;
    if (p.size() < 4 || p.substr(p.size() - 4) != ".m3u") p += ".m3u";
    return p;
}

static void trim(std::string& s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    if (i) s.erase(0, i);
}

static bool loadM3uFile(const std::string& path, std::vector<std::string>& tracks) {
    tracks.clear();
    std::string body;
    if (!sdReadFile(path.c_str(), body)) return false;
    size_t start = 0;
    while (start < body.size()) {
        size_t end = body.find('\n', start);
        if (end == std::string::npos) end = body.size();
        std::string line = body.substr(start, end - start);
        start = end + 1;
        trim(line);
        if (line.empty() || line[0] == '#') continue;
        tracks.push_back(line);
    }
    return true;
}

static void refreshNames() {
    g_names.clear();
    auto files = sdListFiles(PLAYLIST_DIR, ".m3u");
    for (auto& f : files) {
        std::string n = f;
        size_t slash = n.find_last_of('/');
        if (slash != std::string::npos) n = n.substr(slash + 1);
        if (n.size() > 4) n = n.substr(0, n.size() - 4);
        g_names.push_back(n);
    }
    std::sort(g_names.begin(), g_names.end());
}

bool playlistInit() {
    refreshNames();
    if (g_names.empty()) {
        g_active.clear();
        g_tracks.clear();
        g_index = 0;
        return true;
    }
    return playlistLoadByName(g_names[0]);
}

const std::vector<std::string>& playlistNames() { return g_names; }
const std::string& activePlaylistName() { return g_active; }
const std::vector<std::string>& activeTracks() { return g_tracks; }
int activeTrackIndex() { return g_index; }

void playlistSetIndex(int idx) {
    if (g_tracks.empty()) {
        g_index = 0;
        return;
    }
    if (idx < 0) idx = 0;
    if (idx >= (int)g_tracks.size()) idx = (int)g_tracks.size() - 1;
    g_index = idx;
}

static bool trackAt(int idx, std::string& outPath, std::string& outFilename) {
    if (g_tracks.empty() || idx < 0 || idx >= (int)g_tracks.size()) return false;
    outFilename = g_tracks[idx];
    outPath = std::string(MUSIC_DIR "/") + outFilename;
    return true;
}

bool playlistCurrent(std::string& outPath, std::string& outFilename) {
    return trackAt(g_index, outPath, outFilename);
}

bool playlistNextTrack(std::string& outPath, std::string& outFilename) {
    if (g_tracks.empty()) return false;
    g_index = (g_index + 1) % (int)g_tracks.size();
    return trackAt(g_index, outPath, outFilename);
}

bool playlistPrevTrack(std::string& outPath, std::string& outFilename) {
    if (g_tracks.empty()) return false;
    g_index = (g_index - 1 + (int)g_tracks.size()) % (int)g_tracks.size();
    return trackAt(g_index, outPath, outFilename);
}

void playlistNextPlaylist() {
    refreshNames();
    if (g_names.empty()) return;
    auto it = std::find(g_names.begin(), g_names.end(), g_active);
    if (it == g_names.end()) {
        playlistLoadByName(g_names[0]);
        return;
    }
    size_t i = (size_t)(it - g_names.begin());
    i = (i + 1) % g_names.size();
    playlistLoadByName(g_names[i]);
}

void playlistPrevPlaylist() {
    refreshNames();
    if (g_names.empty()) return;
    auto it = std::find(g_names.begin(), g_names.end(), g_active);
    if (it == g_names.end()) {
        playlistLoadByName(g_names[0]);
        return;
    }
    size_t i = (size_t)(it - g_names.begin());
    i = (i + g_names.size() - 1) % g_names.size();
    playlistLoadByName(g_names[i]);
}

bool playlistLoadByName(const std::string& name) {
    g_active = name;
    g_index = 0;
    g_tracks.clear();
    if (!loadM3uFile(playlistPath(name), g_tracks)) {
        g_tracks.clear();
        return false;
    }
    Serial.printf("[playlist] loaded %s (%u tracks)\n", name.c_str(), (unsigned)g_tracks.size());
    return true;
}

bool playlistAddCurrentTrack(const char* filename) {
    if (g_active.empty() || !filename || !filename[0]) return false;
    for (auto& t : g_tracks) {
        if (t == filename) return true;
    }
    g_tracks.push_back(filename);
    return playlistSave(g_active, g_tracks);
}

bool playlistRemoveCurrentTrack() {
    if (g_tracks.empty() || g_active.empty()) return false;
    g_tracks.erase(g_tracks.begin() + g_index);
    if (g_index >= (int)g_tracks.size()) g_index = g_tracks.empty() ? 0 : (int)g_tracks.size() - 1;
    return playlistSave(g_active, g_tracks);
}

bool playlistSave(const std::string& name, const std::vector<std::string>& tracks) {
    std::string body;
    body += "# ";
    body += name;
    body += "\n";
    for (auto& t : tracks) {
        body += t;
        body += "\n";
    }
    bool ok = sdWriteFile(playlistPath(name).c_str(), (const uint8_t*)body.data(), body.size());
    refreshNames();
    if (name == g_active) g_tracks = tracks;
    return ok;
}

bool playlistDelete(const std::string& name) {
    bool ok = sdDeleteFile(playlistPath(name).c_str());
    refreshNames();
    if (g_active == name) {
        if (!g_names.empty()) playlistLoadByName(g_names[0]);
        else {
            g_active.clear();
            g_tracks.clear();
            g_index = 0;
        }
    }
    return ok;
}
