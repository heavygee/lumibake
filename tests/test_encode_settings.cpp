#include "encode_settings.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#ifdef _WIN32
static int unsetenv(const char *name) { return _putenv_s(name, ""); }
static int setenv(const char *name, const char *value, int) { return _putenv_s(name, value); }
#endif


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

    setenv("LUMIBAKE_VIDEO_BITRATE", "6000", 1);
    EncodeSettings ceiling = loadEncodeSettings();
    expect(ceiling.averageBitRate == 6000000, "6000 kbps sits on the VRChat ceiling");
    expect(ceiling.maxBitRate == 6000000, "maxrate stays at the 6 Mbps ceiling");

    setenv("LUMIBAKE_VIDEO_BITRATE", "6001", 1);
    EncodeSettings over = loadEncodeSettings();
    expect(over.averageBitRate == 3500000, "override above 6 Mbps falls back to the default");
    expect(over.maxBitRate == 5000000, "over-ceiling override keeps the default maxrate");
    expect(over.maxBitRate <= 6000000, "maxrate never exceeds 6 Mbps");

    setenv("LUMIBAKE_VIDEO_BITRATE", "20000", 1);
    EncodeSettings huge = loadEncodeSettings();
    expect(huge.averageBitRate == 3500000, "20 Mbps override falls back to the default");
    expect(huge.maxBitRate <= 6000000, "20 Mbps override cannot punch through 6 Mbps");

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
