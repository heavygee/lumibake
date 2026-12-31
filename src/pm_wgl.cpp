// Windows MilkDrop prebake: projectM WGL -> RGBA readback -> ffmpeg h264_nvenc.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>

#include <projectM-4/projectM.h>
#include "encode_settings.h"
#include "ffmpeg_exec.h"
#include "frame_probe.h"
#include "pm_hud.h"
#include "playlist.h"
#include "preset_deck.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>

extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

#ifndef WGL_CONTEXT_MAJOR_VERSION_ARB
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#define WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB 0x00000002
#endif

using PFNWGLCREATECONTEXTATTRIBSARBPROC = HGLRC(WINAPI *)(HDC, HGLRC, const int *);
using PFNWGLSWAPINTERVALEXTPROC = BOOL(WINAPI *)(int);
using BindFramebufferFn = void (*)(unsigned, unsigned);
static BindFramebufferFn pBindFramebuffer = nullptr;

#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif

static double wallNow() {
    static LARGE_INTEGER freq{};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) / double(freq.QuadPart);
}

static void die(const std::string &msg) {
    std::cerr << msg << "\n";
    std::exit(1);
}

static void *loadGlProc(const char *name, void *) {
    void *p = reinterpret_cast<void *>(wglGetProcAddress(name));
    if (!p || p == reinterpret_cast<void *>(1) || p == reinterpret_cast<void *>(2) ||
        p == reinterpret_cast<void *>(3) || p == reinterpret_cast<void *>(-1)) {
        static HMODULE gl = LoadLibraryA("opengl32.dll");
        p = gl ? reinterpret_cast<void *>(GetProcAddress(gl, name)) : nullptr;
    }
    return p;
}

struct GlCtx {
    HWND hwnd{};
    HDC hdc{};
    HGLRC hglrc{};
};

static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static GlCtx makeGl(int w, int h) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"lumibake-wgl";
    wc.style = CS_OWNDC;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        die("RegisterClass failed");

    GlCtx g;
    g.hwnd = CreateWindowExW(0, wc.lpszClassName, L"lumibake", WS_POPUP, 0, 0, w, h, nullptr, nullptr,
                             wc.hInstance, nullptr);
    if (!g.hwnd) die("CreateWindow failed");
    g.hdc = GetDC(g.hwnd);
    if (!g.hdc) die("GetDC failed");

    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    const int pf = ChoosePixelFormat(g.hdc, &pfd);
    if (!pf || !SetPixelFormat(g.hdc, pf, &pfd)) die("SetPixelFormat failed");

    HGLRC tmp = wglCreateContext(g.hdc);
    if (!tmp) die("wglCreateContext failed");
    if (!wglMakeCurrent(g.hdc, tmp)) die("wglMakeCurrent temp failed");

    auto createAttribs = reinterpret_cast<PFNWGLCREATECONTEXTATTRIBSARBPROC>(
        wglGetProcAddress("wglCreateContextAttribsARB"));
    if (createAttribs) {
        const int compat[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3,
                              WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB,
                              0};
        HGLRC next = createAttribs(g.hdc, nullptr, compat);
        if (next) {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(tmp);
            g.hglrc = next;
            if (!wglMakeCurrent(g.hdc, g.hglrc)) die("wglMakeCurrent 3.3 compatibility failed");
        }
    }
    if (!g.hglrc) g.hglrc = tmp;

    const char *renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    const char *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
    std::cerr << "GL_RENDERER=" << (renderer ? renderer : "?") << "\n";
    std::cerr << "GL_VERSION=" << (version ? version : "?") << "\n";
    GLint profileMask = 0;
    glGetIntegerv(0x9126, &profileMask);
    if (profileMask & 0x00000001)
        die("OpenGL core profile cannot draw the HUD; a compatibility context is required");
    pBindFramebuffer = reinterpret_cast<BindFramebufferFn>(loadGlProc("glBindFramebuffer", nullptr));
    auto swapInterval = reinterpret_cast<PFNWGLSWAPINTERVALEXTPROC>(wglGetProcAddress("wglSwapIntervalEXT"));
    if (swapInterval) swapInterval(0);
    glViewport(0, 0, w, h);
    return g;
}

static void bindDefaultFramebuffer() {
    if (pBindFramebuffer) pBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static std::vector<float> decodeStereoF32(const char *path) {
    pid_t pid = 0;
    FILE *fp = ffmpegSpawnRead(
        {"ffmpeg", "-hide_banner", "-loglevel", "error", "-i", path, "-ac", "2", "-ar", "44100",
         "-f", "f32le", "-"},
        &pid);
    if (!fp) die("ffmpeg decode spawn failed");
    std::vector<float> samples;
    float buf[4096];
    while (true) {
        size_t n = fread(buf, sizeof(float), 4096, fp);
        if (n == 0) break;
        samples.insert(samples.end(), buf, buf + n);
    }
    const int decodeRc = ffmpegSpawnClose(fp, pid);
    if (decodeRc != 0) die("ffmpeg decode failed");
    if (samples.size() < 2) die("decoded no audio");
    return samples;
}

static std::string kbps(uint32_t bps) {
    return std::to_string(bps / 1000) + "k";
}

int main(int argc, char **argv) {
    if (argc < 3 || std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h") {
        std::cerr << "usage: lumibake <audio> <out.mp4> [width height] [playlist.txt]\n";
        return argc < 3 ? 2 : 0;
    }
    const char *audioPath = argv[1];
    const char *outPath = argv[2];
    const int W = argc > 4 ? std::atoi(argv[3]) : 1280;
    const int H = argc > 4 ? std::atoi(argv[4]) : 720;
    const char *playlistPath = argc > 5 ? argv[5] : nullptr;
    std::vector<HudTrack> hudTracks;
    if (playlistPath && !hudLoadPlaylist(playlistPath, &hudTracks)) die("playlist empty or unreadable");
    const int FPS = 30;
    const int SR = 44100;
    const int samplesPerFrame = SR / FPS;

    const char *realtimeEnv = std::getenv("LUMIBAKE_REALTIME");
    const bool realtime = realtimeEnv && realtimeEnv[0] && std::strcmp(realtimeEnv, "0") != 0;
    std::cerr << "clock=frame_time pace=" << (realtime ? "realtime" : "accelerated") << "\n";

    const double tStart = wallNow();
    auto pcm = decodeStereoF32(audioPath);
    const double tDecoded = wallNow();
    const int totalFrames = static_cast<int>((pcm.size() / 2) / samplesPerFrame);
    if (totalFrames < 1) die("audio shorter than one frame");

    auto gl = makeGl(W, H);
    if (!hudTracks.empty()) hudInit(W, H);
    const double tGl = wallNow();

    const EncodeSettings encSet = loadEncodeSettings();
    std::cerr << "encode rc=" << encSet.rateControl << " preset=" << encSet.preset
              << " tune=" << encSet.tuning << " bitrate=" << encSet.averageBitRate
              << " maxrate=" << encSet.maxBitRate << " vbv=" << encSet.vbvBufferSize << "\n";

    const char *encEnv = std::getenv("LUMIBAKE_ENCODER");
    const bool useX264 = encEnv && std::strcmp(encEnv, "x264") == 0;
    const std::string vcodec = useX264 ? "libx264" : "h264_nvenc";
    std::vector<std::string> encArgs = {
        "ffmpeg",
        "-y",
        "-hide_banner",
        "-loglevel",
        "error",
        "-f",
        "rawvideo",
        "-pix_fmt",
        "rgba",
        "-s",
        std::to_string(W) + "x" + std::to_string(H),
        "-r",
        "30",
        "-i",
        "pipe:0",
        "-i",
        audioPath,
        "-map",
        "0:v:0",
        "-map",
        "1:a:0",
        "-vf",
        "vflip",
        "-c:v",
        vcodec,
    };
    if (useX264) {
        encArgs.insert(encArgs.end(), {"-preset", "veryfast", "-crf", "23"});
    } else {
        encArgs.insert(encArgs.end(),
                       {"-preset", "p5", "-tune", "hq", "-rc", "vbr", "-b:v", kbps(encSet.averageBitRate),
                        "-maxrate", kbps(encSet.maxBitRate), "-bufsize", kbps(encSet.vbvBufferSize), "-g",
                        "30", "-bf", "0"});
    }
    encArgs.insert(encArgs.end(), {"-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-shortest",
                                   "-movflags", "+faststart", outPath});
    // A still of the render as it goes, for whoever is waiting. Written in
    // place, not renamed over: a failed rename would fail the whole encode.
    const char *previewEnv = std::getenv("LUMIBAKE_PREVIEW_PATH");
    if (previewEnv && previewEnv[0]) {
        encArgs.insert(encArgs.end(), {"-map", "0:v:0", "-vf", "vflip,fps=1/2,scale=480:-2", "-q:v", "5",
                                       "-update", "1", "-f", "image2", previewEnv});
    }

    // How far the encode has got, in ffmpeg's own -progress format.
    const char *progressEnv = std::getenv("LUMIBAKE_PROGRESS_PATH");
    if (progressEnv && progressEnv[0]) {
        encArgs.insert(encArgs.begin() + 1, {"-progress", progressEnv});
    }

    pid_t encPid = 0;
    FILE *encPipe = ffmpegSpawnWrite(encArgs, &encPid);
    if (!encPipe) die("ffmpeg encode spawn failed");
    const double tEncSetup = wallNow();

    std::vector<float> framePcm(static_cast<size_t>(samplesPerFrame * 2));
    std::vector<unsigned char> rgba(static_cast<size_t>(W) * static_cast<size_t>(H) * 4u);
    const bool doFinish = std::getenv("PM_GLFINISH") != nullptr;
    double tRender = 0, tRead = 0, tWrite = 0;
    int pmMajor = 0, pmMinor = 0, pmPatch = 0;
    projectm_get_version_components(&pmMajor, &pmMinor, &pmPatch);
    std::cerr << "projectm_version=" << pmMajor << "." << pmMinor << "." << pmPatch << "\n";
    if (pmMajor < 4 || (pmMajor == 4 && pmMinor < 2)) die("projectM 4.2 or newer is required");

    projectm_handle pm = projectm_create_with_opengl_load_proc(loadGlProc, nullptr);
    if (!pm) die("projectm_create failed; OpenGL context missing?");
    projectm_set_window_size(pm, static_cast<size_t>(W), static_cast<size_t>(H));
    projectm_set_fps(pm, FPS);
    projectm_set_mesh_size(pm, 48, 36);
    projectm_set_preset_duration(pm, 9999.0);
    projectm_set_hard_cut_enabled(pm, false);

    const char *presetDirEnv = std::getenv("LUMIBAKE_PRESET_DIR");
    const std::string presetDir = presetDirEnv ? presetDirEnv : "presets";
    const char *texEnv = std::getenv("LUMIBAKE_TEXTURE_DIR");
    std::vector<const char *> texPaths;
    texPaths.push_back(presetDir.c_str());
    if (texEnv && texEnv[0]) texPaths.push_back(texEnv);
    projectm_set_texture_search_paths(pm, texPaths.data(), texPaths.size());

    std::vector<std::string> presetFiles = listMilkdropPresets(presetDir);
    if (presetFiles.empty()) die("projectM playlist is empty");
    unsigned seed = std::random_device{}();
    if (const char *seedEnv = std::getenv("PM_SEED")) seed = static_cast<unsigned>(std::strtoul(seedEnv, nullptr, 10));
    std::mt19937 rng(seed);
    std::shuffle(presetFiles.begin(), presetFiles.end(), rng);
    size_t presetCursor = 0;
    const char *lockEnv = std::getenv("LUMIBAKE_PRESET_LOCK");
    const bool presetLock = !(lockEnv && std::strcmp(lockEnv, "0") == 0);
    std::string activePresetName;
    auto pickPreset = [&](int trackIndex) {
        const std::string &path = presetFiles[presetCursor % presetFiles.size()];
        presetCursor += 1;
        projectm_set_preset_locked(pm, false);
        projectm_load_preset_file(pm, path.c_str(), false);
        projectm_set_preset_locked(pm, presetLock);
        activePresetName = presetDisplayName(path);
        std::cerr << "preset track=" << (trackIndex + 1) << " index=" << (presetCursor - 1)
                  << " name=" << activePresetName << "\n";
    };
    std::cerr << "preset_pool=" << presetFiles.size() << " seed=" << seed << " lock=" << presetLock
              << " encoder=" << vcodec << " ffmpeg=" << ffmpegBinary() << "\n";
    // Reject a preset that is unusable on this track's audio.
    //
    // Two failure modes otherwise reach the finished tape. One washes the
    // frame to near-white, so the HUD cannot be read and it looks broken. The
    // other is full-saturation colour speckle at pixel scale, which h264
    // cannot carry at any sane bitrate because chroma is subsampled - it
    // arrives as a mess and takes the HUD with it.
    //
    // This cannot be screened offline. These presets are audio-reactive: the
    // one that failed on a real track measured clip=0.021 against pink noise
    // and 0.310 against the music it actually ran with, so a library sweep
    // would have passed it. The only honest place to judge is here.
    const int probeW = std::min(160, W);
    const int probeH = std::min(90, H);
    const int probeX = (W - probeW) / 2;
    const int probeY = (H - probeH) / 2;
    ProbeLimits probeLimits;
    if (const char *e = std::getenv("LUMIBAKE_PROBE_LUMA_MAX")) probeLimits.lumaMax = std::atof(e);
    if (const char *e = std::getenv("LUMIBAKE_PROBE_CLIP_MAX")) probeLimits.clippedMax = std::atof(e);
    if (const char *e = std::getenv("LUMIBAKE_PROBE_CHROMA_MAX")) probeLimits.chromaHfMax = std::atof(e);
    const bool probeOff = std::getenv("LUMIBAKE_PROBE_OFF") != nullptr;
    // Sample twice a second and decide on the first couple of seconds, so a
    // reject costs a moment of one track rather than a whole re-bake.
    const int PROBE_EVERY = 15;
    const int PROBE_SAMPLES = 6;
    const int PROBE_MAX_SWAPS = 4;
    int probeCount = 0, probeBad = 0, probeSwaps = 0;
    double tProbe = 0.0;

    const double tLoop0 = wallNow();
    pickPreset(0);
    int lastTrack = -1;
    for (int i = 0; i < totalFrames; ++i) {
        if (realtime) {
            const double target = tLoop0 + static_cast<double>(i) / FPS;
            while (wallNow() < target) Sleep(1);
        }
        const double tSec = static_cast<double>(i) / FPS;
        projectm_set_frame_time(pm, tSec);
        int trackIndex = 0;
        if (!hudTracks.empty()) {
            double acc = 0;
            for (size_t ti = 0; ti < hudTracks.size(); ++ti) {
                trackIndex = static_cast<int>(ti);
                if (tSec < acc + hudTracks[ti].duration || ti + 1 == hudTracks.size()) break;
                acc += hudTracks[ti].duration;
            }
        }
        if (trackIndex != lastTrack) {
            if (lastTrack >= 0) pickPreset(trackIndex);
            lastTrack = trackIndex;
            probeSwaps = 0;
            probeCount = 0;
            probeBad = 0;
        }
        const size_t off = static_cast<size_t>(i * samplesPerFrame * 2);
        std::memcpy(framePcm.data(), pcm.data() + off, framePcm.size() * sizeof(float));
        projectm_pcm_add_float(pm, framePcm.data(), static_cast<unsigned int>(samplesPerFrame), PROJECTM_STEREO);
        glViewport(0, 0, W, H);
        double t0 = wallNow();
        bindDefaultFramebuffer();
        projectm_opengl_render_frame(pm);
        bindDefaultFramebuffer();
        if (!hudTracks.empty()) hudDraw(static_cast<double>(i) / FPS, hudTracks, activePresetName);
        tRender += wallNow() - t0;

        t0 = wallNow();
        bindDefaultFramebuffer();
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        if (doFinish) glFinish();
        tRead += wallNow() - t0;

        // The frame is already in main memory for the encoder pipe, so judging
        // it costs arithmetic over a small crop and no GL work at all.
        if (!probeOff && probeCount < PROBE_SAMPLES && probeSwaps < PROBE_MAX_SWAPS &&
            i % PROBE_EVERY == 0) {
            const double tp0 = wallNow();
            const unsigned char *origin =
                rgba.data() + (static_cast<size_t>(probeY) * W + probeX) * 4;
            const FrameStats fs = probeFrame(origin, probeW, probeH, W);
            if (isUnusable(fs, probeLimits)) ++probeBad;
            ++probeCount;
            if (probeCount >= PROBE_SAMPLES) {
                // Judge on the run rather than one frame: presets flare briefly.
                if (probeBad * 2 > PROBE_SAMPLES) {
                    ++probeSwaps;
                    std::cerr << "preset rejected track=" << (trackIndex + 1)
                              << " name=" << activePresetName
                              << " luma=" << fs.luma << " clip=" << fs.clipped
                              << " chroma=" << fs.chromaHf
                              << " swap=" << probeSwaps << "\n";
                    pickPreset(trackIndex);
                }
                probeCount = 0;
                probeBad = 0;
            }
            tProbe += wallNow() - tp0;
        }

        t0 = wallNow();
        if (fwrite(rgba.data(), 1, rgba.size(), encPipe) != rgba.size()) die("ffmpeg pipe write failed");
        tWrite += wallNow() - t0;
    }
    const double tLoop1 = wallNow();
    std::cerr << "stage_s decode=" << (tDecoded - tStart) << " wgl=" << (tGl - tDecoded)
              << " setup=" << (tEncSetup - tGl) << " render=" << tRender << " read=" << tRead
              << " write=" << tWrite << " probe=" << tProbe << " loop=" << (tLoop1 - tLoop0) << "\n";
    std::cerr << "last_frame_time=" << projectm_get_last_frame_time(pm) << "\n";

    const int muxRc = ffmpegSpawnClose(encPipe, encPid);
    if (!hudTracks.empty()) hudShutdown();
    projectm_destroy(pm);
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(gl.hglrc);
    ReleaseDC(gl.hwnd, gl.hdc);
    DestroyWindow(gl.hwnd);
    std::cout << "frames=" << totalFrames << " mux_rc=" << muxRc << " size=" << W << "x" << H << "\n";
    return muxRc == 0 ? 0 : 1;
}
