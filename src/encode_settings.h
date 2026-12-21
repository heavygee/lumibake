#pragma once

#include <cstdint>
#include <string>

struct EncodeSettings {
    std::string rateControl;
    std::string preset;
    std::string tuning;
    uint32_t averageBitRate;
    uint32_t maxBitRate;
    uint32_t vbvBufferSize;
    uint32_t vbvInitialDelay;
};

EncodeSettings loadEncodeSettings();
