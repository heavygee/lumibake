// Arithmetic checks for the preset probe. No GL, no GPU: these run anywhere.
#include "../src/frame_probe.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static int failures = 0;

static void expect(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s\n", msg);
        failures += 1;
    }
}

static std::vector<unsigned char> fill(int w, int h, unsigned char r, unsigned char g, unsigned char b) {
    std::vector<unsigned char> buf(static_cast<std::size_t>(w) * h * 4, 255);
    for (int i = 0; i < w * h; ++i) {
        buf[i * 4 + 0] = r;
        buf[i * 4 + 1] = g;
        buf[i * 4 + 2] = b;
    }
    return buf;
}

int main() {
    const int W = 160, H = 90;
    const ProbeLimits limits;

    // A washed-out frame: the failure the operator hit on preset "135".
    auto white = fill(W, H, 250, 248, 252);
    auto s = probeFrame(white.data(), W, H);
    expect(s.luma > 240.0, "near-white frame reads a high luma");
    expect(s.clipped > 0.9, "near-white frame reads as clipping");
    expect(isUnusable(s, limits), "near-white frame is rejected");

    // A mid-grey frame is unremarkable and must pass.
    auto grey = fill(W, H, 110, 110, 110);
    s = probeFrame(grey.data(), W, H);
    expect(!isUnusable(s, limits), "flat mid-grey is accepted");
    expect(s.chromaHf < 0.001, "flat grey has no chroma detail");

    // Bright but not clipping - a sunlit-looking preset still passes, because
    // brightness alone was never the complaint.
    auto bright = fill(W, H, 200, 200, 200);
    s = probeFrame(bright.data(), W, H);
    expect(s.luma > 150.0 && s.clipped < 0.01, "bright-but-unclipped reads as such");
    expect(!isUnusable(s, limits), "bright without clipping is accepted");

    // Busy but single-hued, like the cyan preset the operator did NOT object
    // to: strong luma structure, chroma that varies smoothly.
    std::vector<unsigned char> cyan(static_cast<std::size_t>(W) * H * 4, 255);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const unsigned char v = static_cast<unsigned char>((x * 7 + y * 3) % 200);
            cyan[(y * W + x) * 4 + 0] = 0;
            cyan[(y * W + x) * 4 + 1] = v;
            cyan[(y * W + x) * 4 + 2] = v;
        }
    s = probeFrame(cyan.data(), W, H);
    expect(!isUnusable(s, limits), "busy single-hue is accepted");

    // Full-saturation per-pixel colour speckle: the track-6 failure.
    std::vector<unsigned char> speckle(static_cast<std::size_t>(W) * H * 4, 255);
    std::srand(1);
    for (int i = 0; i < W * H; ++i) {
        speckle[i * 4 + 0] = static_cast<unsigned char>(std::rand() % 256);
        speckle[i * 4 + 1] = static_cast<unsigned char>(std::rand() % 256);
        speckle[i * 4 + 2] = static_cast<unsigned char>(std::rand() % 256);
    }
    s = probeFrame(speckle.data(), W, H);
    expect(s.chromaHf > limits.chromaHfMax, "colour speckle exceeds the chroma limit");
    expect(isUnusable(s, limits), "colour speckle is rejected");

    // A region cut from a larger buffer must read the same as the same pixels
    // packed on their own: the stride is what makes an in-place crop possible.
    const int BIG_W = 400, BIG_H = 200;
    std::vector<unsigned char> big(static_cast<std::size_t>(BIG_W) * BIG_H * 4, 0);
    std::srand(7);
    for (int i = 0; i < BIG_W * BIG_H; ++i) {
        big[i * 4 + 0] = static_cast<unsigned char>(std::rand() % 256);
        big[i * 4 + 1] = static_cast<unsigned char>(std::rand() % 256);
        big[i * 4 + 2] = static_cast<unsigned char>(std::rand() % 256);
    }
    const int cx = 50, cy = 30;
    const FrameStats region = probeFrame(big.data() + (static_cast<std::size_t>(cy) * BIG_W + cx) * 4, W, H, BIG_W);
    std::vector<unsigned char> packed(static_cast<std::size_t>(W) * H * 4);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            for (int c = 0; c < 4; ++c)
                packed[(y * W + x) * 4 + c] = big[((cy + y) * BIG_W + (cx + x)) * 4 + c];
    const FrameStats packedStats = probeFrame(packed.data(), W, H);
    expect(std::abs(region.luma - packedStats.luma) < 1e-9, "a strided crop matches the packed same pixels (luma)");
    expect(std::abs(region.chromaHf - packedStats.chromaHf) < 1e-9, "a strided crop matches the packed same pixels (chroma)");

    // Degenerate inputs must not crash or report anything.
    s = probeFrame(nullptr, W, H);
    expect(s.luma == 0.0 && s.chromaHf == 0.0, "a null buffer yields zeroes");
    s = probeFrame(speckle.data(), 1, 1);
    expect(s.chromaHf == 0.0, "a single column has no horizontal pairs");

    if (failures == 0) std::printf("test_frame_probe: all checks passed\n");
    return failures ? 1 : 0;
}
