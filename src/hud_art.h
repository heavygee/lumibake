#pragma once
#include <string>
#include <vector>

struct HudArtImage {
    int w = 0;
    int h = 0;
    std::vector<unsigned char> rgba;
};

bool hudDecodeArt(const char *path, int maxSide, HudArtImage *out);
