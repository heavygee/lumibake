#include "hud_layout.h"

#include <algorithm>
#include <cmath>

static double clamp01(double v) {
    if (v < 0) return 0;
    if (v > 1) return 1;
    return v;
}

static double smooth(double t) {
    t = clamp01(t);
    return t * t * (3.0 - 2.0 * t);
}

static double smoother(double t) {
    t = clamp01(t);
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

static double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

HudLayout hudLayout(double tSec, const std::vector<HudTrack> &tracks) {
    HudLayout out;
    if (tracks.empty()) return out;
    if (tSec < 0) tSec = 0;

    double mixDur = 0;
    for (const auto &t : tracks) mixDur += std::max(0.0, t.duration);
    out.count = static_cast<int>(tracks.size());
    out.mixDur = mixDur;
    out.mixT = mixDur > 0 ? std::min(tSec, mixDur) : 0;
    out.mixFrac = mixDur > 0 ? clamp01(out.mixT / mixDur) : 0;
    out.showMixBar = false;
    out.showTrackBar = true;
    out.trackBarPx = 2;

    int idx = 0;
    double acc = 0;
    for (size_t i = 0; i < tracks.size(); ++i) {
        const double dur = std::max(0.0, tracks[i].duration);
        if (tSec < acc + dur || i + 1 == tracks.size()) {
            idx = static_cast<int>(i);
            break;
        }
        acc += dur;
    }

    const HudTrack &cur = tracks[static_cast<size_t>(idx)];
    const double dur = std::max(0.0, cur.duration);
    double trackT = std::max(0.0, tSec - acc);
    if (dur > 0) trackT = std::min(trackT, dur);
    const double remaining = std::max(0.0, dur - trackT);
    const double scale = dur > 0 ? std::min(1.0, dur / 100.0) : 1.0;
    const double fadeSec = 30.0 * scale;
    const double returnLead = 60.0 * scale;
    const double upLead = 30.0 * scale;
    const double smallLead = 10.0 * scale;
    const double handoffSec = 1.65;
    const bool last = idx + 1 == out.count;

    out.idx = idx;
    out.trackT = trackT;
    out.trackDur = dur;
    out.trackFrac = dur > 0 ? clamp01(trackT / dur) : 0;
    out.slot = std::to_string(idx + 1) + "/" + std::to_string(out.count);

    if (idx > 0) {
        const HudTrack &prev = tracks[static_cast<size_t>(idx - 1)];
        out.prevArtist = prev.artist;
        out.prevTitle = prev.title;
        out.prevAlbum = prev.album;
        if (trackT < handoffSec) out.handoff = static_cast<float>(1.0 - smoother(trackT / handoffSec));
    }

    if (!last) {
        const HudTrack &nxt = tracks[static_cast<size_t>(idx + 1)];
        out.nextArtist = nxt.artist;
        out.nextTitle = nxt.title;
        out.nextAlbum = nxt.album;
    }

    const bool inHandoffIn = out.handoff > 0;
    if (inHandoffIn) {
        out.nowScale = 1;
        out.nowOpacity = 1;
        out.showUpNext = false;
        out.clockOpacity = 0;
        out.upNextLabelOpacity = 0.90f * out.handoff;
        return out;
    }

    if (trackT < fadeSec && fadeSec > 0) {
        const double u = smooth(trackT / fadeSec);
        out.nowOpacity = static_cast<float>(lerp(1.0, 0.50, u));
        out.nowScale = static_cast<float>(lerp(1.0, 0.58, u));
    } else if (remaining > returnLead) {
        out.nowOpacity = 0.50f;
        out.nowScale = 0.58f;
    } else if (remaining > upLead && returnLead > upLead) {
        const double u = smooth((returnLead - remaining) / (returnLead - upLead));
        out.nowOpacity = static_cast<float>(lerp(0.50, 0.90, u));
        out.nowScale = 0.58f;
    } else {
        out.nowOpacity = 0.90f;
        if (remaining > smallLead && upLead > smallLead) {
            const double u = smooth((upLead - remaining) / (upLead - smallLead));
            out.nowScale = static_cast<float>(lerp(0.58, 0.40, u));
        } else {
            out.nowScale = 0.40f;
        }
    }

    out.clockOpacity = out.nowOpacity;
    if (!last && remaining <= upLead && upLead > 0) {
        out.showUpNext = true;
        const double fadeSec = std::min(2.0, std::max(0.4, upLead * 0.25));
        const double into = upLead - remaining;
        const double fade = into < fadeSec ? smooth(into / fadeSec) : 1.0;
        out.upNextOpacity = static_cast<float>(0.90 * fade);
        out.upNextLabelOpacity = out.upNextOpacity;
        out.clockOpacity = static_cast<float>(out.nowOpacity * (1.0 - fade));
        const double u = smooth(1.0 - remaining / upLead);
        out.upNextScale = static_cast<float>(lerp(0.40, 1.0, u));
    }

    return out;
}

std::string hudVizLabel(const std::string &presetName) {
    if (presetName.empty()) return {};
    std::string name = presetName;
    if (name.size() >= 5) {
        std::string tail = name.substr(name.size() - 5);
        for (char &c : tail) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        if (tail == ".milk") name.resize(name.size() - 5);
    }
    if (name.empty()) return {};
    return "VIZ: " + name;
}
