#pragma once
#include <string>
#include <vector>

struct HudTrack {
    std::string artist;
    std::string title;
    std::string album;
    double duration = 0;
};

bool hudLoadPlaylist(const char *path, std::vector<HudTrack> *out);
