#include "frame_probe.h"

#include <cmath>
#include <cstdlib>

namespace {

// Rec.601 luma, which is what the encoder's Y plane carries.
inline double luma8(double r, double g, double b) {
    return 0.299 * r + 0.587 * g + 0.114 * b;
}

} // namespace

FrameStats probeFrame(const unsigned char *rgba, int width, int height, int strideInPixels) {
    FrameStats out;
    if (!rgba || width <= 1 || height <= 0) return out;
    const int stride = strideInPixels > 0 ? strideInPixels : width;

    const std::size_t pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    double lumaSum = 0.0;
    std::size_t clipped = 0;

    // Horizontal neighbour differences in the two chroma-difference channels.
    // Measured at the crop's own resolution: the crop is a native-resolution
    // cut of the frame, not a scaled copy, so pixel-scale noise survives.
    // A linear downscale would average exactly the thing being looked for.
    double chromaSum = 0.0;
    std::size_t chromaPairs = 0;

    for (int y = 0; y < height; ++y) {
        const unsigned char *row = rgba + static_cast<std::size_t>(y) * static_cast<std::size_t>(stride) * 4;
        for (int x = 0; x < width; ++x) {
            const double r = row[x * 4 + 0];
            const double g = row[x * 4 + 1];
            const double b = row[x * 4 + 2];
            const double yv = luma8(r, g, b);
            lumaSum += yv;
            if (yv >= 235.0) ++clipped;

            if (x + 1 < width) {
                const double r2 = row[(x + 1) * 4 + 0];
                const double g2 = row[(x + 1) * 4 + 1];
                const double b2 = row[(x + 1) * 4 + 2];
                // R-G and B-G stand in for the U and V planes closely enough
                // to rank presets, and need no colour conversion.
                chromaSum += std::fabs((r - g) - (r2 - g2));
                chromaSum += std::fabs((b - g) - (b2 - g2));
                ++chromaPairs;
            }
        }
    }

    out.luma = lumaSum / static_cast<double>(pixels);
    out.clipped = static_cast<double>(clipped) / static_cast<double>(pixels);
    // Two channels accumulated per pair.
    out.chromaHf = chromaPairs ? chromaSum / (2.0 * static_cast<double>(chromaPairs)) : 0.0;
    return out;
}

bool isUnusable(const FrameStats &stats, const ProbeLimits &limits) {
    const bool blownOut = stats.luma > limits.lumaMax && stats.clipped > limits.clippedMax;
    const bool colourNoise = stats.chromaHf > limits.chromaHfMax;
    return blownOut || colourNoise;
}
