#pragma once
#include <string>
#include <vector>

struct HudTrack {
    std::string artist;
    std::string title;
    std::string album;
    double duration = 0;
    std::string art;
};

bool hudLoadPlaylist(const char *path, std::vector<HudTrack> *out);
