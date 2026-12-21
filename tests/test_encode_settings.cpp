#include "encode_settings.h"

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
    unsetenv("LUMIBAKE_VIDEO_BITRATE");
    EncodeSettings defaults = loadEncodeSettings();
    expect(defaults.rateControl == "vbr", "default rate control is VBR");
    expect(defaults.preset == "p5", "default preset is P5");
    expect(defaults.tuning == "hq", "default tuning is high quality");
    expect(defaults.averageBitRate == 3500000, "default video bitrate is 3.5 Mbps");
    expect(defaults.maxBitRate == 5000000, "default max bitrate is 5 Mbps");
    expect(defaults.vbvBufferSize == 7000000, "default VBV buffer is 7 Mbit");
    expect(defaults.vbvInitialDelay == 7000000, "default VBV delay matches the buffer");

    setenv("LUMIBAKE_VIDEO_BITRATE", "2500", 1);
    EncodeSettings lower = loadEncodeSettings();
    expect(lower.averageBitRate == 2500000, "env bitrate is kilobits per second");
    expect(lower.maxBitRate == 4000000, "max bitrate stays above the target");
    expect(lower.vbvBufferSize == 5000000, "VBV buffer follows the target");

    setenv("LUMIBAKE_VIDEO_BITRATE", "nope", 1);
    EncodeSettings bad = loadEncodeSettings();
    expect(bad.averageBitRate == 3500000, "invalid env keeps the default bitrate");

    if (failures) {
        std::fprintf(stderr, "%d encode settings tests failed\n", failures);
        return 1;
    }
    std::puts("encode settings tests ok");
    return 0;
}
