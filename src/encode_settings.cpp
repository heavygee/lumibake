#include "encode_settings.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace {

constexpr uint32_t kDefaultKbps = 3500;
constexpr uint32_t kDefaultMaxBps = 5000000;
constexpr uint32_t kHardMaxBps = 6000000;
constexpr uint32_t kMinKbps = 500;
constexpr uint32_t kMaxKbps = 6000;

uint32_t parseBitrateKbps() {
    const char *raw = std::getenv("LUMIBAKE_VIDEO_BITRATE");
    if (!raw || raw[0] == '\0') return kDefaultKbps;
    char *end = nullptr;
    unsigned long value = std::strtoul(raw, &end, 10);
    if (end == raw || *end != '\0') return kDefaultKbps;
    if (value < kMinKbps || value > kMaxKbps) return kDefaultKbps;
    return static_cast<uint32_t>(value);
}

}  // namespace

EncodeSettings loadEncodeSettings() {
    const uint32_t kbps = parseBitrateKbps();
    EncodeSettings out;
    out.rateControl = "vbr";
    out.preset = "p5";
    out.tuning = "hq";
    out.averageBitRate = kbps * 1000;
    if (kbps == kDefaultKbps) {
        out.maxBitRate = kDefaultMaxBps;
    } else {
        out.maxBitRate = std::min(kHardMaxBps, kbps * 1600);
        if (out.maxBitRate < out.averageBitRate) out.maxBitRate = out.averageBitRate;
    }
    if (out.maxBitRate > kHardMaxBps) out.maxBitRate = kHardMaxBps;
    out.vbvBufferSize = out.averageBitRate * 2;
    out.vbvInitialDelay = out.vbvBufferSize;
    return out;
}
