#pragma once

#include <cstddef>

// Measurements taken from a rendered frame to decide whether a preset is
// usable. Kept free of GL and of the render loop so the arithmetic can be
// tested on any machine.
struct FrameStats {
    // Mean luma, 0-255.
    double luma = 0.0;
    // Fraction of the sampled pixels at or above near-white.
    double clipped = 0.0;
    // Mean absolute horizontal difference of the two chroma-difference
    // channels. Smooth or single-hued images score near zero however busy
    // they look; full-saturation colour speckle scores high.
    double chromaHf = 0.0;
};

// Thresholds are deliberately a parameter rather than constants: they depend
// on the resolution the crop is taken at, and must be recalibrated if that
// changes.
struct ProbeLimits {
    double lumaMax = 150.0;
    double clippedMax = 0.20;
    double chromaHfMax = 20.0;
};

// Measure an RGBA region. `strideInPixels` is the width of the buffer the
// region is cut from; pass 0 when the region is tightly packed. A crop rather
// than a scaled copy is deliberate - downscaling averages away the pixel-scale
// colour noise this exists to catch.
FrameStats probeFrame(const unsigned char *rgba, int width, int height, int strideInPixels = 0);

// A preset is unusable when it washes out - very bright AND clipping a large
// part of the frame, which is what makes the HUD unreadable - or when it is
// colour noise at pixel scale, which h264 cannot carry at any sane bitrate
// because chroma is subsampled.
bool isUnusable(const FrameStats &stats, const ProbeLimits &limits);
