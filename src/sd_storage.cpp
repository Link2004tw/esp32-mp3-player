#include "sd_storage.h"
#include "config.h"

#include <SPI.h>

static bool g_sdOk = false;

bool sdInit() {
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    g_sdOk = SD.begin(SD_CS);
    if (!g_sdOk) {
        Serial.println("[SD] mount failed");
        return false;
    }
    Serial.println("[SD] mounted");
    sdEnsureDirs();
    return true;
}

bool sdEnsureDirs() {
    if (!g_sdOk) return false;
    if (!SD.exists(MUSIC_DIR)) SD.mkdir(MUSIC_DIR);
    if (!SD.exists(PLAYLIST_DIR)) SD.mkdir(PLAYLIST_DIR);
    return true;
}

fs::FS& sdFS() { return SD; }

std::vector<std::string> sdListFiles(const char* dir, const char* ext) {
    std::vector<std::string> out;
    if (!g_sdOk) return out;
    File root = SD.open(dir);
    if (!root || !root.isDirectory()) {
        if (root) root.close();
        return out;
    }
    File f = root.openNextFile();
    while (f) {
        if (!f.isDirectory()) {
            const char* name = f.name();
            size_t len = strlen(name);
            size_t elen = strlen(ext);
            if (len >= elen && strcasecmp(name + len - elen, ext) == 0) {
                out.emplace_back(name);
            }
        }
        f.close();
        f = root.openNextFile();
    }
    root.close();
    return out;
}

std::vector<std::string> sdListMp3(const char* dir) {
    return sdListFiles(dir, ".mp3");
}

bool sdReadFile(const char* path, std::string& out) {
    if (!g_sdOk) return false;
    File f = SD.open(path, FILE_READ);
    if (!f) return false;
    out.resize(f.size());
    size_t n = f.read((uint8_t*)&out[0], out.size());
    f.close();
    out.resize(n);
    return true;
}

bool sdWriteFile(const char* path, const uint8_t* data, size_t len) {
    if (!g_sdOk) return false;
    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;
    size_t n = f.write(data, len);
    f.close();
    return n == len;
}

bool sdAppendFile(const char* path, const uint8_t* data, size_t len) {
    if (!g_sdOk) return false;
    File f = SD.open(path, FILE_APPEND);
    if (!f) return false;
    size_t n = f.write(data, len);
    f.close();
    return n == len;
}

bool sdDeleteFile(const char* path) {
    if (!g_sdOk) return false;
    return SD.remove(path);
}

bool sdExists(const char* path) {
    if (!g_sdOk) return false;
    return SD.exists(path);
}

File sdOpen(const char* path, const char* mode) {
    return SD.open(path, mode);
}
