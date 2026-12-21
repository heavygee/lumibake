#include "ffmpeg_exec.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

static int failures = 0;

static void expect(bool cond, const char *msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s\n", msg);
        failures += 1;
    }
}

static std::string slurp(FILE *fp) {
    std::string out;
    char buf[256];
    while (true) {
        size_t n = std::fread(buf, 1, sizeof(buf), fp);
        if (n == 0) break;
        out.append(buf, n);
    }
    return out;
}

static std::string readFile(const std::string &path) {
    std::ifstream in(path);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

static void expectNoShellCalls(const std::string &path) {
    std::string src = readFile(path);
    expect(!src.empty(), (path + " is readable").c_str());
    expect(src.find("popen(") == std::string::npos, (path + " does not call popen").c_str());
    expect(src.find("_popen(") == std::string::npos, (path + " does not call _popen").c_str());
    expect(src.find("system(") == std::string::npos, (path + " does not call system").c_str());
    expect(src.find("/bin/sh") == std::string::npos, (path + " does not invoke /bin/sh").c_str());
}

static std::string tempRoot() {
#ifdef _WIN32
    char buf[MAX_PATH];
    const DWORD n = GetTempPathA(MAX_PATH, buf);
    return n ? std::string(buf) : std::string(".\\");
#else
    return "/tmp/";
#endif
}

static void removeFile(const std::string &path) {
    std::remove(path.c_str());
}

static bool existsFile(const std::string &path) {
    std::ifstream in(path);
    return static_cast<bool>(in);
}

int main() {
    const std::string pwned = tempRoot() + "lumibake-ffmpeg-exec-pwned";
    removeFile(pwned);

    pid_t pid = 0;
#ifdef _WIN32
    const std::string echoBin = LUMIBAKE_ECHO_ARG;
    const std::string trueBin = echoBin;
    const std::string falseBin = "lumibake-missing-binary-xyz";
#else
    const std::string echoBin = "/bin/echo";
    const std::string trueBin = "/bin/true";
    const std::string falseBin = "/bin/false";
#endif
    const std::string payload =
        std::string("ok;'") + ";touch " + pwned + ";$(touch " + pwned + ")";
    FILE *fp = ffmpegSpawnRead({echoBin, payload}, &pid);
    expect(fp != nullptr, "echo spawn returns a pipe");
    std::string echoed = fp ? slurp(fp) : "";
    expect(fp && ffmpegSpawnClose(fp, pid) == 0, "echo spawn exits 0");
    expect(echoed.find(payload) != std::string::npos, "metacharacters stay literal");
    expect(!existsFile(pwned), "echo argv does not run a shell");

    expect(ffmpegRunArgv({trueBin
#ifdef _WIN32
                          ,
                          "ok"
#endif
                         }) == 0,
           "true exits 0");
    expect(ffmpegRunArgv({falseBin}) != 0, "false exits nonzero");

    const char *requireFfmpeg = std::getenv("LUMIBAKE_REQUIRE_FFMPEG");
    bool haveFfmpeg = ffmpegRunArgv({"ffmpeg", "-hide_banner", "-loglevel", "error", "-version"}) == 0;
    if (requireFfmpeg && requireFfmpeg[0] != '\0') expect(haveFfmpeg, "ffmpeg is installed");
    if (haveFfmpeg) {
        const std::string wav = tempRoot() + "lumibake-src.wav";
        const std::string nasty = tempRoot() + "lumibake-in's;$(x)`id` file.wav";
        removeFile(nasty);
        removeFile(pwned);
        expect(ffmpegRunArgv({"ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-f", "lavfi", "-i",
                              "sine=frequency=440:duration=0.05", "-ac", "2", "-ar", "44100", wav}) == 0,
               "fixture wav encodes");
#ifdef _WIN32
        expect(CopyFileA(wav.c_str(), nasty.c_str(), FALSE) != 0, "nasty filename copies");
#else
        expect(ffmpegRunArgv({"cp", wav, nasty}) == 0, "nasty filename copies");
#endif
        pid_t decodePid = 0;
        FILE *pcm = ffmpegSpawnRead({"ffmpeg", "-hide_banner", "-loglevel", "error", "-i", nasty, "-ac", "2",
                                     "-ar", "44100", "-f", "f32le", "-"},
                                    &decodePid);
        expect(pcm != nullptr, "decode spawn accepts a quoted filename");
        float sample = 0;
        size_t n = pcm ? std::fread(&sample, sizeof(float), 1, pcm) : 0;
        expect(n == 1, "decode returns PCM");
        float drain[1024];
        while (pcm && std::fread(drain, sizeof(float), 1024, pcm) > 0) {
        }
        expect(pcm && ffmpegSpawnClose(pcm, decodePid) == 0, "decode exits 0");
        removeFile(nasty);
        removeFile(wav);
    }

#ifdef _WIN32
    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_wgl.cpp");
#else
    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_nvenc_gl.cpp");
#endif
    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/ffmpeg_exec.cpp");
    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/hud_art.cpp");
#ifdef _WIN32
    std::string baker = readFile(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_wgl.cpp");
#else
    std::string baker = readFile(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_nvenc_gl.cpp");
#endif
    expect(baker.find("ffmpegSpawnRead") != std::string::npos, "baker decodes through argv spawn");
#ifdef _WIN32
    expect(baker.find("ffmpegSpawnWrite") != std::string::npos, "baker encodes through argv spawn");
#else
    expect(baker.find("ffmpegRunArgv") != std::string::npos, "baker muxes through argv spawn");
#endif
    std::string helper = readFile(std::string(LUMIBAKE_SOURCE_DIR) + "/src/ffmpeg_exec.cpp");
#ifdef _WIN32
    expect(helper.find("CreateProcessW") != std::string::npos, "helper uses CreateProcessW");
#else
    expect(helper.find("posix_spawnp") != std::string::npos, "helper uses posix_spawnp");
#endif

    if (failures) {
        std::fprintf(stderr, "%d ffmpeg exec tests failed\n", failures);
        return 1;
    }
    std::puts("ffmpeg exec tests ok");
    return 0;
}
