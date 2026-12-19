#pragma once
#include "playlist.h"

void hudInit(int width, int height);
void hudDraw(double tSec, const std::vector<HudTrack> &tracks);
void hudShutdown();
