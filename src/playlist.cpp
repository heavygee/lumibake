#include "playlist.h"

#include <fstream>
#include <sstream>

bool hudLoadPlaylist(const char *path, std::vector<HudTrack> *out) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) parts.push_back(item);
        if (parts.size() < 4) continue;
        HudTrack t;
        t.artist = parts[0];
        t.title = parts[1];
        t.album = parts[2];
        t.duration = std::stod(parts[3]);
        out->push_back(t);
    }
    return !out->empty();
}
