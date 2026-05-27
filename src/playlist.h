#pragma once

#include <string>
#include <vector>

bool playlistInit();
const std::vector<std::string>& playlistNames();
const std::string& activePlaylistName();
const std::vector<std::string>& activeTracks();
int activeTrackIndex();
void playlistSetIndex(int idx);
bool playlistNextTrack(std::string& outPath, std::string& outFilename);
bool playlistPrevTrack(std::string& outPath, std::string& outFilename);
bool playlistCurrent(std::string& outPath, std::string& outFilename);
void playlistNextPlaylist();
void playlistPrevPlaylist();
bool playlistAddCurrentTrack(const char* filename);
bool playlistRemoveCurrentTrack();
bool playlistSave(const std::string& name, const std::vector<std::string>& tracks);
bool playlistDelete(const std::string& name);
bool playlistLoadByName(const std::string& name);
