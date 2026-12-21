#include "hud_art.h"
#include "ffmpeg_exec.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static bool probeSize(const char *path, int *w, int *h) {
    pid_t pid = -1;
    FILE *fp = ffmpegSpawnRead(
        {"ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height",
         "-of", "csv=p=0:s=x", path},
        &pid);
    if (!fp) return false;
    int gotW = 0, gotH = 0;
    const int n = std::fscanf(fp, "%dx%d", &gotW, &gotH);
    char drain[64];
    while (std::fread(drain, 1, sizeof(drain), fp) > 0) {
    }
    const int rc = ffmpegSpawnClose(fp, pid);
    if (rc != 0 || n != 2 || gotW < 1 || gotH < 1) return false;
    *w = gotW;
    *h = gotH;
    return true;
}

static void fitSize(int srcW, int srcH, int maxSide, int *outW, int *outH) {
    if (maxSide < 1) maxSide = 1;
    if (srcW <= maxSide && srcH <= maxSide) {
        *outW = srcW;
        *outH = srcH;
        return;
    }
    if (srcW >= srcH) {
        *outW = maxSide;
        *outH = std::max(1, static_cast<int>(std::lround(static_cast<double>(srcH) * maxSide / srcW)));
    } else {
        *outH = maxSide;
        *outW = std::max(1, static_cast<int>(std::lround(static_cast<double>(srcW) * maxSide / srcH)));
    }
}

bool hudDecodeArt(const char *path, int maxSide, HudArtImage *out) {
    if (out) {
        out->w = 0;
        out->h = 0;
        out->rgba.clear();
    }
    if (!path || !path[0] || !out) return false;
    int srcW = 0, srcH = 0;
    if (!probeSize(path, &srcW, &srcH)) return false;
    int w = 0, h = 0;
    fitSize(srcW, srcH, maxSide, &w, &h);
    const std::string scale = "scale=" + std::to_string(w) + ":" + std::to_string(h);
    pid_t pid = -1;
    FILE *fp = ffmpegSpawnRead({"ffmpeg", "-hide_banner", "-loglevel", "error", "-i", path, "-vf",
                                scale, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgba", "-"},
                               &pid);
    if (!fp) return false;
    const size_t need = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    std::vector<unsigned char> rgba(need);
    const size_t n = std::fread(rgba.data(), 1, need, fp);
    char drain[256];
    while (std::fread(drain, 1, sizeof(drain), fp) > 0) {
    }
    const int rc = ffmpegSpawnClose(fp, pid);
    if (rc != 0 || n != need) return false;
    out->w = w;
    out->h = h;
    out->rgba = std::move(rgba);
    return true;
}
