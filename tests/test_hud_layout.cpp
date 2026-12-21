#include "hud_layout.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;

static void expect(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s\n", msg);
        failures += 1;
    }
}

static bool near(double a, double b, double eps = 0.02) {
    return std::fabs(a - b) <= eps;
}

static std::vector<HudTrack> threeLong() {
    return {
        {"Stereolab", "Three-Dee Melodie", "Mars Audiac Quintet", 180.0},
        {"Stereolab", "Wow and Flutter", "Mars Audiac Quintet", 180.0},
        {"Stereolab", "Ping Pong", "Mars Audiac Quintet", 180.0},
    };
}

int main() {
    const auto tracks = threeLong();

    HudLayout empty = hudLayout(0, {});
    expect(empty.count == 0, "empty playlist has no HUD");

    HudLayout start = hudLayout(0.0, tracks);
    expect(start.idx == 0, "starts on track 1");
    expect(start.count == 3, "three tracks");
    expect(start.slot == "1/3", "ring label is 1/3");
    expect(!start.showMixBar, "mix progress is not a top bar");
    expect(start.showTrackBar, "track keeps the only progress bar");
    expect(near(start.trackBarPx, 2.0), "track bar is 2px");
    expect(near(start.mixFrac, 0.0), "mix starts empty");
    expect(near(start.nowScale, 1.0), "changeover type is full size");
    expect(near(start.nowOpacity, 1.0), "changeover type is fully opaque");
    expect(!start.showUpNext, "no up-next at song start");

    HudLayout mid = hudLayout(45.0, tracks);
    expect(near(mid.nowOpacity, 0.50), "mid-song opacity settles at 50%");
    expect(near(mid.nowScale, 0.58, 0.03), "mid-song type shrinks to about 58%");
    expect(!mid.showUpNext, "no up-next mid-song");
    expect(near(mid.clockOpacity, mid.nowOpacity), "clock follows now-playing opacity mid-song");
    expect(mid.slot == "1/3", "still track 1 at 45s");

    HudLayout rise = hudLayout(180.0 - 45.0, tracks);
    expect(rise.nowOpacity >= 0.69f && rise.nowOpacity < 0.92f, "opacity climbs back before the last minute ends");
    expect(!rise.showUpNext, "up-next waits until the last 30s");

    HudLayout upStart = hudLayout(180.0 - 30.0, tracks);
    expect(upStart.showUpNext, "up-next window opens at 30s remaining");
    expect(upStart.upNextOpacity < 0.08f, "up-next fades in instead of popping on");
    expect(upStart.clockOpacity < 0.95f, "clock begins fading as up-next arrives");

    HudLayout upFade = hudLayout(180.0 - 29.2, tracks);
    expect(upFade.upNextOpacity > 0.15f && upFade.upNextOpacity < 0.75f, "up-next is mid-fade shortly after it appears");

    HudLayout up = hudLayout(180.0 - 20.0, tracks);
    expect(up.showUpNext, "up-next is on in the last 30s");
    expect(near(up.upNextOpacity, 0.90), "up-next holds at 90% after the fade-in");
    expect(up.clockOpacity < 0.05f, "clock is gone once up-next has arrived");
    expect(up.nextTitle == "Wow and Flutter", "up-next names the following track");
    expect(up.nowScale < 0.58, "now-playing shrinks during the handoff");

    HudLayout small = hudLayout(180.0 - 10.0, tracks);
    expect(small.nowScale <= 0.42, "now-playing is smallest by 10s from the cut");
    expect(small.showUpNext, "up-next still present at 10s");
    expect(small.upNextScale > small.nowScale, "up-next is larger than now-playing at 10s");

    HudLayout nearCut = hudLayout(180.0 - 0.05, tracks);
    expect(nearCut.upNextScale >= 0.95, "up-next is changeover size at the cut");

    HudLayout cut = hudLayout(180.0 + 0.20, tracks);
    expect(cut.idx == 1, "second track after the cut");
    expect(cut.slot == "2/3", "ring label advances");
    expect(cut.handoff > 0.90f, "handoff eases in slowly just after the cut");
    expect(cut.upNextLabelOpacity > 0.70f, "UP NEXT label is still mostly visible at the start of the slide");

    HudLayout slide = hudLayout(180.0 + 0.40, tracks);
    expect(slide.handoff > 0.80f, "up-next slide is still near its start at 0.4s");
    expect(slide.clockOpacity < 0.25f, "clock stays quiet while the title is sliding in");

    HudLayout midSlide = hudLayout(180.0 + 1.00, tracks);
    expect(midSlide.handoff > 0.15f && midSlide.handoff < 0.85f, "up-next slide is still traveling at 1.0s");

    HudLayout slideDone = hudLayout(180.0 + 1.80, tracks);
    expect(slideDone.handoff <= 0.0f, "up-next slide has settled by 1.8s");
    expect(slideDone.clockOpacity > 0.80f, "clock is back once the slide has settled");

    expect(hudVizLabel("Unchained - Goofy Beat Detection.milk") == "VIZ: Unchained - Goofy Beat Detection",
           "viz label prefixes VIZ: and drops the milk suffix");
    expect(hudVizLabel("Rovastar & Geiss - Approach (Vectrip Mix)") == "VIZ: Rovastar & Geiss - Approach (Vectrip Mix)",
           "viz label keeps a name that has no suffix");
    expect(hudVizLabel("").empty(), "empty preset name draws no viz label");

    HudLayout last = hudLayout(360.0 + 40.0, tracks);
    expect(last.idx == 2, "last track");
    expect(last.slot == "3/3", "ring label is 3/3");
    expect(!last.showUpNext, "last track has no up-next");

    HudLayout end = hudLayout(540.0, tracks);
    expect(near(end.mixFrac, 1.0), "mix ring fills at the end");

    std::vector<HudTrack> shortTracks = {
        {"A", "Short One", "", 40.0},
        {"A", "Short Two", "", 40.0},
    };
    HudLayout shortMid = hudLayout(14.0, shortTracks);
    expect(near(shortMid.nowOpacity, 0.50, 0.05), "short tracks still reach mid opacity");
    HudLayout shortUp = hudLayout(40.0 - 8.0, shortTracks);
    expect(shortUp.showUpNext, "short tracks compress the up-next window");
    expect(shortUp.nextTitle == "Short Two", "short up-next names track 2");

    if (failures) {
        std::fprintf(stderr, "%d hud layout tests failed\n", failures);
        return 1;
    }
    std::puts("hud layout tests ok");
    return 0;
}
