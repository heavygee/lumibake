#include "playlist.h"

#include <fstream>
#include <sstream>

static std::string trimCr(std::string s) {
    if (!s.empty() && s.back() == '\r') s.pop_back();
    return s;
}

static std::string playlistDir(const char *path) {
    std::string p = path ? path : "";
    const auto slash = p.find_last_of("/\\");
    if (slash == std::string::npos) return ".";
    if (slash == 0) return p.substr(0, 1);
    return p.substr(0, slash);
}

static bool isAbsolutePath(const std::string &p) {
    if (p.empty()) return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    return p.size() >= 2 && ((p[0] >= 'A' && p[0] <= 'Z') || (p[0] >= 'a' && p[0] <= 'z')) &&
           p[1] == ':';
}

static std::string resolveArtPath(const std::string &dir, const std::string &art) {
    if (art.empty()) return {};
    if (isAbsolutePath(art)) return art;
    if (dir.empty() || dir == ".") return art;
    return dir + "/" + art;
}

bool hudLoadPlaylist(const char *path, std::vector<HudTrack> *out) {
    std::ifstream in(path);
    if (!in) return false;
    const std::string dir = playlistDir(path);
    std::string line;
    while (std::getline(in, line)) {
        line = trimCr(line);
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) parts.push_back(trimCr(item));
        if (parts.size() < 4) continue;
        HudTrack t;
        t.artist = parts[0];
        t.title = parts[1];
        t.album = parts[2];
        t.duration = std::stod(parts[3]);
        if (parts.size() >= 5) {
            std::string art = parts[4];
            while (!art.empty() && (art.front() == ' ' || art.front() == '\t')) art.erase(art.begin());
            while (!art.empty() && (art.back() == ' ' || art.back() == '\t')) art.pop_back();
            t.art = resolveArtPath(dir, art);
        }
        out->push_back(t);
    }
    return !out->empty();
}
