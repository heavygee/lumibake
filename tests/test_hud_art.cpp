#include "hud_art.h"

#include <cstdio>
#include <cstdlib>
#include <string>

static int failures = 0;

static void expect(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s\n", msg);
        failures += 1;
    }
}

int main() {
    const std::string jpg = "/tmp/lumibake-hud-art-red.jpg";
    const std::string png = "/tmp/lumibake-hud-art-green.png";
    std::string cmd =
        "ffmpeg -y -hide_banner -loglevel error -f lavfi -i color=c=red:s=64x64:d=1 -frames:v 1 " +
        jpg;
    expect(std::system(cmd.c_str()) == 0, "fixture jpeg encodes");
    cmd = "ffmpeg -y -hide_banner -loglevel error -f lavfi -i color=c=lime:s=32x48:d=1 -frames:v 1 " +
          png;
    expect(std::system(cmd.c_str()) == 0, "fixture png encodes");

    HudArtImage red;
    expect(hudDecodeArt(jpg.c_str(), 128, &red), "jpeg cover decodes");
    expect(red.w == 64 && red.h == 64, "jpeg keeps square size");
    expect(red.rgba.size() == static_cast<size_t>(red.w) * static_cast<size_t>(red.h) * 4u,
           "jpeg rgba is packed");
    expect(red.rgba.size() >= 4 && red.rgba[0] > 200 && red.rgba[1] < 40 && red.rgba[2] < 40,
           "jpeg first pixel is red");

    HudArtImage green;
    expect(hudDecodeArt(png.c_str(), 128, &green), "png cover decodes");
    expect(green.w == 32 && green.h == 48, "png keeps native size under the cap");
    expect(green.rgba.size() >= 4 && green.rgba[1] > 200, "png first pixel is green");

    HudArtImage missing;
    expect(!hudDecodeArt("/tmp/lumibake-hud-art-missing.jpg", 128, &missing), "missing art fails");

    const std::string big = "/tmp/lumibake-hud-art-big.jpg";
    cmd = "ffmpeg -y -hide_banner -loglevel error -f lavfi -i color=c=blue:s=400x200:d=1 -frames:v 1 " +
          big;
    expect(std::system(cmd.c_str()) == 0, "large fixture encodes");
    HudArtImage scaled;
    expect(hudDecodeArt(big.c_str(), 128, &scaled), "large cover decodes");
    expect(scaled.w <= 128 && scaled.h <= 128, "decode caps the long side");
    expect(scaled.w == 128 && scaled.h == 64, "decode preserves aspect");

    if (failures) {
        std::fprintf(stderr, "%d hud art tests failed\n", failures);
        return 1;
    }
    std::puts("hud art tests ok");
    return 0;
}
