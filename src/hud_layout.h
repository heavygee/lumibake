#pragma once
#include "playlist.h"

#include <string>
#include <vector>

struct HudLayout {
    int idx = 0;
    int count = 0;
    double mixT = 0;
    double mixDur = 0;
    double mixFrac = 0;
    double trackT = 0;
    double trackDur = 0;
    double trackFrac = 0;
    bool showMixBar = false;
    bool showTrackBar = false;
    float trackBarPx = 2;
    float nowScale = 1;
    float nowOpacity = 1;
    float upNextScale = 0;
    float upNextOpacity = 0;
    float upNextLabelOpacity = 0;
    float clockOpacity = 1;
    float handoff = 0;
    bool showUpNext = false;
    std::string slot;
    std::string nextArtist;
    std::string nextTitle;
    std::string nextAlbum;
    std::string prevArtist;
    std::string prevTitle;
    std::string prevAlbum;
};

HudLayout hudLayout(double tSec, const std::vector<HudTrack> &tracks);
std::string hudVizLabel(const std::string &presetName);
