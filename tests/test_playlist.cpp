#include "playlist.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

static int failures = 0;

static void expect(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s\n", msg);
        failures += 1;
    }
}

int main() {
    namespace fs = std::filesystem;
    const fs::path tmp = fs::temp_directory_path();
    const fs::path path = tmp / "lumibake-playlist-test.txt";
    {
        std::ofstream out(path);
        out << "Stereolab|Ping Pong|Emperor Tomato Ketchup|134.400000\n";
        out << "\n";
        out << "broken-line\n";
        out << "Stereolab|Brakhage|Dots and Loops|330.466667\n";
    }
    std::vector<HudTrack> tracks;
    expect(hudLoadPlaylist(path.string().c_str(), &tracks), "playlist loads");
    expect(tracks.size() == 2, "skips blank and short lines");
    expect(tracks[0].title == "Ping Pong", "first title");
    expect(tracks[1].album == "Dots and Loops", "second album");
    expect(std::fabs(tracks[0].duration - 134.4) < 1e-6, "first duration");
    expect(tracks[0].art.empty(), "four-column lines have no art path");

    const fs::path artDir = tmp / "lumibake-playlist-art";
    const fs::path artList = artDir / "playlist.txt";
    const fs::path absCover = tmp / "lumibake-abs-cover.png";
    {
        fs::create_directories(artDir);
        std::ofstream out(artList);
        out << "Enigma|Sadeness|MCMXC a.D.|240|cover-000.jpg\n";
        out << "Enigma|Mea Culpa|MCMXC a.D.|300|" << absCover.generic_string() << "\n";
        out << "Enigma|Principles|MCMXC a.D.|180|\n";
    }
    std::vector<HudTrack> artTracks;
    expect(hudLoadPlaylist(artList.string().c_str(), &artTracks), "art playlist loads");
    expect(artTracks.size() == 3, "art playlist keeps three tracks");
    const std::string expectedRel = artDir.string() + "/cover-000.jpg";
    expect(artTracks[0].art == expectedRel || artTracks[0].art == (artDir / "cover-000.jpg").string(),
           "relative art path resolves against the playlist directory");
    expect(artTracks[1].art == absCover.generic_string() || artTracks[1].art == absCover.string(),
           "absolute art path stays absolute");
    expect(artTracks[2].art.empty(), "empty fifth column leaves art unset");

    std::vector<HudTrack> empty;
    expect(!hudLoadPlaylist((tmp / "lumibake-missing-playlist.txt").string().c_str(), &empty),
           "missing file fails");
    if (failures) {
        std::fprintf(stderr, "%d playlist tests failed\n", failures);
        return 1;
    }
    std::puts("playlist tests ok");
    return 0;
}
