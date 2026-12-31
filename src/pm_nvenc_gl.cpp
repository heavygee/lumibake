// GPU-resident MilkDrop prebake: projectM EGL -> GL texture -> NVENC OpenGL.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <ffnvcodec/nvEncodeAPI.h>
#include <projectM-4/projectM.h>
#include "encode_settings.h"
#include "frame_probe.h"
#include "ffmpeg_exec.h"
#include "pm_hud.h"
#include "playlist.h"
#include "preset_deck.h"

#include <dlfcn.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

static double wallNow() {
    timespec ts{};
    syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts);
    return double(ts.tv_sec) + double(ts.tv_nsec) * 1e-9;
}

static void die(const std::string &msg) {
    std::cerr << msg << "\n";
    std::exit(1);
}

struct EglCtx {
    EGLDisplay dpy{};
    EGLSurface surf{};
    EGLContext ctx{};
};

static EglCtx makeEgl(int w, int h) {
    EglCtx e;
    e.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (e.dpy == EGL_NO_DISPLAY) die("eglGetDisplay failed");
    if (!eglInitialize(e.dpy, nullptr, nullptr)) die("eglInitialize failed");
    const EGLint cfgAttr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 16,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_NONE};
    EGLConfig cfg{};
    EGLint n = 0;
    if (!eglChooseConfig(e.dpy, cfgAttr, &cfg, 1, &n) || n < 1) die("eglChooseConfig failed");
    const EGLint pbAttr[] = {EGL_WIDTH, w, EGL_HEIGHT, h, EGL_NONE};
    e.surf = eglCreatePbufferSurface(e.dpy, cfg, pbAttr);
    if (e.surf == EGL_NO_SURFACE) die("eglCreatePbufferSurface failed");
    if (!eglBindAPI(EGL_OPENGL_API)) die("eglBindAPI failed");
    const EGLint ctxCompat[] = {
        EGL_CONTEXT_MAJOR_VERSION, 3,
        EGL_CONTEXT_MINOR_VERSION, 3,
        EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT,
        EGL_NONE};
    e.ctx = eglCreateContext(e.dpy, cfg, EGL_NO_CONTEXT, ctxCompat);
    if (e.ctx == EGL_NO_CONTEXT) die("eglCreateContext failed; OpenGL 3.3 compatibility is required for the HUD");
    if (!eglMakeCurrent(e.dpy, e.surf, e.surf, e.ctx)) die("eglMakeCurrent failed");
    std::cerr << "GL_RENDERER=" << glGetString(GL_RENDERER) << "\n";
    std::cerr << "GL_VERSION=" << glGetString(GL_VERSION) << "\n";
    return e;
}

static void *pmLoadProc(const char *name, void *) {
    void *p = reinterpret_cast<void *>(eglGetProcAddress(name));
    if (!p) p = dlsym(RTLD_DEFAULT, name);
    return p;
}

#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_RGBA8 0x8058
#endif

using GenFramebuffersFn = void (*)(GLsizei, GLuint *);
using BindFramebufferFn = void (*)(GLenum, GLuint);
using FramebufferTexture2DFn = void (*)(GLenum, GLenum, GLenum, GLuint, GLint);
using CheckFramebufferStatusFn = GLenum (*)(GLenum);
using BlitFramebufferFn = void (*)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
using DeleteFramebuffersFn = void (*)(GLsizei, const GLuint *);

static GenFramebuffersFn pGenFramebuffers;
static BindFramebufferFn pBindFramebuffer;
static FramebufferTexture2DFn pFramebufferTexture2D;
static CheckFramebufferStatusFn pCheckFramebufferStatus;
static BlitFramebufferFn pBlitFramebuffer;
static DeleteFramebuffersFn pDeleteFramebuffers;

static void *glProc(const char *name) {
    void *p = reinterpret_cast<void *>(eglGetProcAddress(name));
    if (!p) p = dlsym(RTLD_DEFAULT, name);
    return p;
}

static void loadFboFns() {
    pGenFramebuffers = reinterpret_cast<GenFramebuffersFn>(glProc("glGenFramebuffers"));
    pBindFramebuffer = reinterpret_cast<BindFramebufferFn>(glProc("glBindFramebuffer"));
    pFramebufferTexture2D = reinterpret_cast<FramebufferTexture2DFn>(glProc("glFramebufferTexture2D"));
    pCheckFramebufferStatus = reinterpret_cast<CheckFramebufferStatusFn>(glProc("glCheckFramebufferStatus"));
    pBlitFramebuffer = reinterpret_cast<BlitFramebufferFn>(glProc("glBlitFramebuffer"));
    pDeleteFramebuffers = reinterpret_cast<DeleteFramebuffersFn>(glProc("glDeleteFramebuffers"));
    if (!pGenFramebuffers || !pBindFramebuffer || !pFramebufferTexture2D || !pCheckFramebufferStatus || !pBlitFramebuffer)
        die("FBO entry points missing");
}

static std::vector<float> decodeStereoF32(const char *path) {
    pid_t pid = -1;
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
    int decodeRc = ffmpegSpawnClose(fp, pid);
    if (decodeRc != 0) die("ffmpeg decode failed");
    if (samples.size() < 2) die("decoded no audio");
    return samples;
}

struct Nv {
    void *lib = nullptr;
    NV_ENCODE_API_FUNCTION_LIST api{};
    void *enc = nullptr;
};

static void nvCheck(NVENCSTATUS st, const char *what, Nv &nv) {
    if (st == NV_ENC_SUCCESS) return;
    const char *detail = "";
    if (nv.enc && nv.api.nvEncGetLastErrorString) detail = nv.api.nvEncGetLastErrorString(nv.enc);
    std::cerr << what << " failed status=" << int(st) << " " << detail << "\n";
    std::exit(1);
}

static Nv openNvenc() {
    Nv nv;
    nv.lib = dlopen("libnvidia-encode.so.1", RTLD_NOW);
    if (!nv.lib) die(std::string("dlopen nvenc: ") + dlerror());
    auto getMax = reinterpret_cast<NVENCSTATUS (*)(uint32_t *)>(dlsym(nv.lib, "NvEncodeAPIGetMaxSupportedVersion"));
    auto create = reinterpret_cast<NVENCSTATUS (*)(NV_ENCODE_API_FUNCTION_LIST *)>(dlsym(nv.lib, "NvEncodeAPICreateInstance"));
    if (!getMax || !create) die("nvenc symbols missing");
    uint32_t maxVer = 0;
    if (getMax(&maxVer) != NV_ENC_SUCCESS) die("NvEncodeAPIGetMaxSupportedVersion failed");
    uint32_t driverPacked = ((maxVer >> 4) << 0) | ((maxVer & 0xf) << 24);
    std::cerr << "nvenc driver " << (maxVer >> 4) << "." << (maxVer & 0xf)
              << " header " << NVENCAPI_MAJOR_VERSION << "." << NVENCAPI_MINOR_VERSION << "\n";
    if ((maxVer >> 4) < NVENCAPI_MAJOR_VERSION) die("driver NVENC older than headers");
    nv.api.version = NV_ENCODE_API_FUNCTION_LIST_VER;
    if (create(&nv.api) != NV_ENC_SUCCESS) die("NvEncodeAPICreateInstance failed");
    NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS sess{};
    sess.version = NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS_VER;
    sess.deviceType = NV_ENC_DEVICE_TYPE_OPENGL;
    sess.device = nullptr;
    sess.apiVersion = NVENCAPI_VERSION;
    nvCheck(nv.api.nvEncOpenEncodeSessionEx(&sess, &nv.enc), "nvEncOpenEncodeSessionEx", nv);
    (void)driverPacked;
    return nv;
}

struct Slot {
    GLuint tex = 0;
    GLuint fbo = 0;
    NV_ENC_INPUT_RESOURCE_OPENGL_TEX gl{};
    NV_ENC_REGISTERED_PTR registered = nullptr;
    NV_ENC_OUTPUT_PTR bitstream = nullptr;
    NV_ENC_INPUT_PTR mapped = nullptr;
    bool inFlight = false;
};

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
    const int RING = 8;

    const char *realtimeEnv = std::getenv("LUMIBAKE_REALTIME");
    const bool realtime = realtimeEnv && realtimeEnv[0] && std::strcmp(realtimeEnv, "0") != 0;
    std::cerr << "clock=frame_time pace=" << (realtime ? "realtime" : "accelerated") << "\n";

    const double tStart = wallNow();
    auto pcm = decodeStereoF32(audioPath);
    const double tDecoded = wallNow();
    const int totalFrames = static_cast<int>((pcm.size() / 2) / samplesPerFrame);
    if (totalFrames < 1) die("audio shorter than one frame");

    auto egl = makeEgl(W, H);
    loadFboFns();
    if (!hudTracks.empty()) hudInit(W, H);
    const double tEgl = wallNow();

    Nv nv = openNvenc();
    const EncodeSettings encSet = loadEncodeSettings();
    std::cerr << "encode rc=" << encSet.rateControl
              << " preset=" << encSet.preset
              << " tune=" << encSet.tuning
              << " bitrate=" << encSet.averageBitRate
              << " maxrate=" << encSet.maxBitRate
              << " vbv=" << encSet.vbvBufferSize << "\n";
    NV_ENC_PRESET_CONFIG preset{};
    preset.version = NV_ENC_PRESET_CONFIG_VER;
    preset.presetCfg.version = NV_ENC_CONFIG_VER;
    nvCheck(nv.api.nvEncGetEncodePresetConfigEx(
                nv.enc, NV_ENC_CODEC_H264_GUID, NV_ENC_PRESET_P5_GUID,
                NV_ENC_TUNING_INFO_HIGH_QUALITY, &preset),
            "nvEncGetEncodePresetConfigEx", nv);
    NV_ENC_CONFIG cfg = preset.presetCfg;
    cfg.gopLength = FPS;
    cfg.frameIntervalP = 1;
    cfg.rcParams.rateControlMode = NV_ENC_PARAMS_RC_VBR;
    cfg.rcParams.averageBitRate = encSet.averageBitRate;
    cfg.rcParams.maxBitRate = encSet.maxBitRate;
    cfg.rcParams.vbvBufferSize = encSet.vbvBufferSize;
    cfg.rcParams.vbvInitialDelay = encSet.vbvInitialDelay;
    cfg.rcParams.enableLookahead = 0;
    cfg.rcParams.lookaheadDepth = 0;
    cfg.encodeCodecConfig.h264Config.repeatSPSPPS = 1;
    cfg.encodeCodecConfig.h264Config.idrPeriod = FPS;

    NV_ENC_INITIALIZE_PARAMS init{};
    init.version = NV_ENC_INITIALIZE_PARAMS_VER;
    init.encodeGUID = NV_ENC_CODEC_H264_GUID;
    init.presetGUID = NV_ENC_PRESET_P5_GUID;
    init.encodeWidth = W;
    init.encodeHeight = H;
    init.darWidth = W;
    init.darHeight = H;
    init.frameRateNum = FPS;
    init.frameRateDen = 1;
    init.enablePTD = 1;
    init.encodeConfig = &cfg;
    init.tuningInfo = NV_ENC_TUNING_INFO_HIGH_QUALITY;
    init.maxEncodeWidth = W;
    init.maxEncodeHeight = H;
    nvCheck(nv.api.nvEncInitializeEncoder(nv.enc, &init), "nvEncInitializeEncoder", nv);
    const double tNvenc = wallNow();

    std::vector<Slot> ring(RING);
    for (int i = 0; i < RING; ++i) {
        Slot &sl = ring[i];
        glGenTextures(1, &sl.tex);
        glBindTexture(GL_TEXTURE_2D, sl.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        pGenFramebuffers(1, &sl.fbo);
        pBindFramebuffer(GL_FRAMEBUFFER, sl.fbo);
        pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sl.tex, 0);
        if (pCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) die("FBO incomplete");
        sl.gl.texture = sl.tex;
        sl.gl.target = GL_TEXTURE_2D;
        NV_ENC_REGISTER_RESOURCE rr{};
        rr.version = NV_ENC_REGISTER_RESOURCE_VER;
        rr.resourceType = NV_ENC_INPUT_RESOURCE_TYPE_OPENGL_TEX;
        rr.resourceToRegister = &sl.gl;
        rr.width = W;
        rr.height = H;
        rr.pitch = W * 4;
        rr.bufferFormat = NV_ENC_BUFFER_FORMAT_ABGR;
        rr.bufferUsage = NV_ENC_INPUT_IMAGE;
        nvCheck(nv.api.nvEncRegisterResource(nv.enc, &rr), "nvEncRegisterResource", nv);
        sl.registered = rr.registeredResource;
        NV_ENC_CREATE_BITSTREAM_BUFFER bb{};
        bb.version = NV_ENC_CREATE_BITSTREAM_BUFFER_VER;
        nvCheck(nv.api.nvEncCreateBitstreamBuffer(nv.enc, &bb), "nvEncCreateBitstreamBuffer", nv);
        sl.bitstream = bb.bitstreamBuffer;
    }
    pBindFramebuffer(GL_FRAMEBUFFER, 0);

    const std::string rawPath = std::string(outPath) + ".h264";
    FILE *raw = fopen(rawPath.c_str(), "wb");
    if (!raw) die("open h264 failed");

    auto drainSlot = [&](Slot &sl) {
        if (!sl.inFlight) return;
        NV_ENC_LOCK_BITSTREAM lock{};
        lock.version = NV_ENC_LOCK_BITSTREAM_VER;
        lock.outputBitstream = sl.bitstream;
        nvCheck(nv.api.nvEncLockBitstream(nv.enc, &lock), "nvEncLockBitstream", nv);
        if (fwrite(lock.bitstreamBufferPtr, 1, lock.bitstreamSizeInBytes, raw) != lock.bitstreamSizeInBytes)
            die("short write h264");
        nvCheck(nv.api.nvEncUnlockBitstream(nv.enc, sl.bitstream), "nvEncUnlockBitstream", nv);
        if (sl.mapped) nvCheck(nv.api.nvEncUnmapInputResource(nv.enc, sl.mapped), "nvEncUnmapInputResource", nv);
        sl.mapped = nullptr;
        sl.inFlight = false;
    };

    std::vector<float> framePcm(static_cast<size_t>(samplesPerFrame * 2));
    int submitted = 0;
    const bool doFinish = std::getenv("PM_GLFINISH") != nullptr;
    double tRender = 0, tBlit = 0, tEnc = 0, tDrain = 0;
    int presetDriftFrames = 0;
    int pmMajor = 0, pmMinor = 0, pmPatch = 0;
    projectm_get_version_components(&pmMajor, &pmMinor, &pmPatch);
    std::cerr << "projectm_version=" << pmMajor << "." << pmMinor << "." << pmPatch << "\n";
    if (pmMajor < 4 || (pmMajor == 4 && pmMinor < 2)) die("projectM 4.2 or newer is required");

    projectm_handle pm = projectm_create_with_opengl_load_proc(pmLoadProc, nullptr);
    if (!pm) die("projectm_create failed; OpenGL context missing?");
    projectm_set_window_size(pm, static_cast<size_t>(W), static_cast<size_t>(H));
    projectm_set_fps(pm, FPS);
    projectm_set_mesh_size(pm, 48, 36);
    projectm_set_preset_duration(pm, 9999.0);
    projectm_set_hard_cut_enabled(pm, false);

    const char *presetDirEnv = std::getenv("LUMIBAKE_PRESET_DIR");
    const std::string presetDir = presetDirEnv ? presetDirEnv : "/usr/share/projectM/presets";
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
        std::cerr << "preset track=" << (trackIndex + 1)
                  << " index=" << (presetCursor - 1)
                  << " name=" << activePresetName << "\n";
    };
    std::cerr << "preset_pool=" << presetFiles.size() << " seed=" << seed << " lock=" << presetLock << "\n";

    // Reject a preset that is unusable on this track's audio.
    //
    // Two failure modes get through otherwise. One washes the frame to
    // near-white, so the HUD cannot be read and it looks broken. The other is
    // full-saturation colour speckle at pixel scale, which h264 cannot carry
    // at any sane bitrate because chroma is subsampled - it arrives as a mess
    // and takes the HUD with it.
    //
    // This cannot be screened offline: these presets are audio-reactive, and
    // the one that failed on a real track measured clip=0.021 against pink
    // noise versus 0.310 on the music it actually ran against. So the only
    // honest place to judge is here, on the frames being rendered.
    //
    // The crop is a native-resolution cut, never a scaled copy: a linear
    // downscale averages away precisely the pixel-scale noise being hunted.
    const int probeW = std::min(160, W);
    const int probeH = std::min(90, H);
    const int probeX = (W - probeW) / 2;
    const int probeY = (H - probeH) / 2;
    std::vector<unsigned char> probeBuf(static_cast<size_t>(probeW) * probeH * 4);
    ProbeLimits probeLimits;
    if (const char *e = std::getenv("LUMIBAKE_PROBE_LUMA_MAX")) probeLimits.lumaMax = std::atof(e);
    if (const char *e = std::getenv("LUMIBAKE_PROBE_CLIP_MAX")) probeLimits.clippedMax = std::atof(e);
    if (const char *e = std::getenv("LUMIBAKE_PROBE_CHROMA_MAX")) probeLimits.chromaHfMax = std::atof(e);
    const bool probeOff = std::getenv("LUMIBAKE_PROBE_OFF") != nullptr;
    // Sample a couple of times a second and judge on the first few seconds of
    // a track, so a reject costs a moment of that track rather than a re-bake.
    const int PROBE_EVERY = 15;
    const int PROBE_SAMPLES = 6;
    const int PROBE_MAX_SWAPS = 4;
    int probeCount = 0, probeBad = 0, probeSwaps = 0;
    double tProbe = 0.0;
    auto resetProbe = [&]() { probeCount = 0; probeBad = 0; };

    // The same keys ffmpeg -progress writes, since this path drives NVENC itself.
    const char *progressEnv = std::getenv("LUMIBAKE_PROGRESS_PATH");
    std::ofstream progressFile;
    if (progressEnv && progressEnv[0]) progressFile.open(progressEnv, std::ios::app);

    const double tLoop0 = wallNow();
    pickPreset(0);
    int lastTrack = -1;
    for (int i = 0; i < totalFrames; ++i) {
        Slot &sl = ring[i % RING];
        if (progressFile && i % FPS == 0) {
            progressFile << "frame=" << i << "\nout_time_us=" << static_cast<long long>(i) * 1000000 / FPS
                         << "\nprogress=continue" << std::endl;
        }
        double t0 = wallNow();
        drainSlot(sl);
        tDrain += wallNow() - t0;

        if (realtime) {
            const double target = tLoop0 + static_cast<double>(i) / FPS;
            while (true) {
                const double now = wallNow();
                if (now >= target) break;
                const double rem = target - now;
                timespec ts{};
                ts.tv_sec = static_cast<time_t>(rem);
                ts.tv_nsec = static_cast<long>((rem - static_cast<double>(ts.tv_sec)) * 1e9);
                nanosleep(&ts, nullptr);
            }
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
            resetProbe();
        }
        const size_t off = static_cast<size_t>(i * samplesPerFrame * 2);
        std::memcpy(framePcm.data(), pcm.data() + off, framePcm.size() * sizeof(float));
        projectm_pcm_add_float(pm, framePcm.data(), static_cast<unsigned int>(samplesPerFrame), PROJECTM_STEREO);
        pBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, W, H);
        t0 = wallNow();
        projectm_opengl_render_frame(pm);
        pBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!hudTracks.empty()) hudDraw(static_cast<double>(i) / FPS, hudTracks, activePresetName);
        tRender += wallNow() - t0;

        if (!probeOff && probeCount < PROBE_SAMPLES && probeSwaps < PROBE_MAX_SWAPS &&
            i % PROBE_EVERY == 0) {
            const double tp0 = wallNow();
            pBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glReadPixels(probeX, probeY, probeW, probeH, GL_RGBA, GL_UNSIGNED_BYTE, probeBuf.data());
            const FrameStats fs = probeFrame(probeBuf.data(), probeW, probeH);
            if (isUnusable(fs, probeLimits)) ++probeBad;
            ++probeCount;
            if (probeCount >= PROBE_SAMPLES) {
                // Judge on the run, not on one frame: presets flare briefly.
                if (probeBad * 2 > PROBE_SAMPLES) {
                    ++probeSwaps;
                    std::cerr << "preset rejected track=" << (trackIndex + 1)
                              << " name=" << activePresetName
                              << " luma=" << fs.luma << " clip=" << fs.clipped
                              << " chroma=" << fs.chromaHf
                              << " swap=" << probeSwaps << "\n";
                    pickPreset(trackIndex);
                }
                resetProbe();
            }
            tProbe += wallNow() - tp0;
        }

        t0 = wallNow();
        pBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        pBindFramebuffer(GL_DRAW_FRAMEBUFFER, sl.fbo);
        pBlitFramebuffer(0, 0, W, H, 0, H, W, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        pBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (doFinish) glFinish();
        tBlit += wallNow() - t0;

        t0 = wallNow();
        NV_ENC_MAP_INPUT_RESOURCE map{};
        map.version = NV_ENC_MAP_INPUT_RESOURCE_VER;
        map.registeredResource = sl.registered;
        nvCheck(nv.api.nvEncMapInputResource(nv.enc, &map), "nvEncMapInputResource", nv);
        sl.mapped = map.mappedResource;

        NV_ENC_PIC_PARAMS pic{};
        pic.version = NV_ENC_PIC_PARAMS_VER;
        pic.inputWidth = W;
        pic.inputHeight = H;
        pic.inputPitch = W * 4;
        pic.inputBuffer = sl.mapped;
        pic.outputBitstream = sl.bitstream;
        pic.bufferFmt = map.mappedBufferFmt;
        pic.pictureStruct = NV_ENC_PIC_STRUCT_FRAME;
        pic.inputTimeStamp = i;
        NVENCSTATUS st = nv.api.nvEncEncodePicture(nv.enc, &pic);
        if (st != NV_ENC_SUCCESS && st != NV_ENC_ERR_NEED_MORE_INPUT) nvCheck(st, "nvEncEncodePicture", nv);
        sl.inFlight = true;
        submitted++;
        tEnc += wallNow() - t0;
    }
    const double tLoop1 = wallNow();
    std::cerr << "stage_s decode=" << (tDecoded - tStart)
              << " egl=" << (tEgl - tDecoded)
              << " setup=" << (tNvenc - tEgl)
              << " render=" << tRender << " blit=" << tBlit << " encode=" << tEnc
              << " drain=" << tDrain << " probe=" << tProbe << " loop=" << (tLoop1 - tLoop0) << "\n";
    std::cerr << "preset_drift_frames=" << presetDriftFrames << "\n";
    std::cerr << "last_frame_time=" << projectm_get_last_frame_time(pm) << "\n";

    NV_ENC_PIC_PARAMS eos{};
    eos.version = NV_ENC_PIC_PARAMS_VER;
    eos.encodePicFlags = NV_ENC_PIC_FLAG_EOS;
    nvCheck(nv.api.nvEncEncodePicture(nv.enc, &eos), "nvEncEncodePicture EOS", nv);
    for (int i = 0; i < RING; ++i) drainSlot(ring[submitted % RING]), submitted++;
    // Drain any remaining in-flight slots in ring order.
    for (auto &sl : ring) drainSlot(sl);
    fclose(raw);

    int muxRc = ffmpegRunArgv({"ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-fflags", "+genpts",
                               "-r", "30", "-i", rawPath, "-i", audioPath, "-map", "0:v:0", "-map", "1:a:0",
                               "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", outPath});

    for (auto &sl : ring) {
        if (sl.registered) nv.api.nvEncUnregisterResource(nv.enc, sl.registered);
        if (sl.bitstream) nv.api.nvEncDestroyBitstreamBuffer(nv.enc, sl.bitstream);
        if (sl.fbo && pDeleteFramebuffers) pDeleteFramebuffers(1, &sl.fbo);
        if (sl.tex) glDeleteTextures(1, &sl.tex);
    }
    nv.api.nvEncDestroyEncoder(nv.enc);
    if (!hudTracks.empty()) hudShutdown();
    projectm_destroy(pm);
    eglMakeCurrent(egl.dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(egl.dpy, egl.ctx);
    eglDestroySurface(egl.dpy, egl.surf);
    eglTerminate(egl.dpy);
    std::cout << "frames=" << totalFrames << " mux_rc=" << muxRc << " size=" << W << "x" << H << "\n";
    return muxRc == 0 ? 0 : 1;
}
