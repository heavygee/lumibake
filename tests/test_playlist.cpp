#include "playlist.h"

#include <cmath>
#include <cstdio>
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
    const char *path = "/tmp/lumibake-playlist-test.txt";
    {
        std::ofstream out(path);
        out << "Stereolab|Ping Pong|Emperor Tomato Ketchup|134.400000\n";
        out << "\n";
        out << "broken-line\n";
        out << "Stereolab|Brakhage|Dots and Loops|330.466667\n";
    }
    std::vector<HudTrack> tracks;
    expect(hudLoadPlaylist(path, &tracks), "playlist loads");
    expect(tracks.size() == 2, "skips blank and short lines");
    expect(tracks[0].title == "Ping Pong", "first title");
    expect(tracks[1].album == "Dots and Loops", "second album");
    expect(std::fabs(tracks[0].duration - 134.4) < 1e-6, "first duration");
    std::vector<HudTrack> empty;
    expect(!hudLoadPlaylist("/tmp/lumibake-missing-playlist.txt", &empty), "missing file fails");
    if (failures) {
        std::fprintf(stderr, "%d playlist tests failed\n", failures);
        return 1;
    }
    std::puts("playlist tests ok");
    return 0;
}
