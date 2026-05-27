#pragma once

#include "config.h"

#include <FS.h>
#include <SD.h>
#include <vector>
#include <string>

bool sdInit();
bool sdEnsureDirs();
std::vector<std::string> sdListMp3(const char* dir = MUSIC_DIR);
std::vector<std::string> sdListFiles(const char* dir, const char* ext);
bool sdReadFile(const char* path, std::string& out);
bool sdWriteFile(const char* path, const uint8_t* data, size_t len);
bool sdAppendFile(const char* path, const uint8_t* data, size_t len);
bool sdDeleteFile(const char* path);
bool sdExists(const char* path);
File sdOpen(const char* path, const char* mode = FILE_READ);
fs::FS& sdFS();
