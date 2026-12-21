#include "ffmpeg_exec.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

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
    expect(src.find("system(") == std::string::npos, (path + " does not call system").c_str());
    expect(src.find("/bin/sh") == std::string::npos, (path + " does not invoke /bin/sh").c_str());
}

int main() {
    const std::string pwned = "/tmp/lumibake-ffmpeg-exec-pwned";
    unlink(pwned.c_str());

    pid_t pid = -1;
    const std::string payload =
        std::string("ok;'") + ";touch " + pwned + ";$(touch " + pwned + ")";
    FILE *fp = ffmpegSpawnRead({"/bin/echo", payload}, &pid);
    expect(fp != nullptr, "echo spawn returns a pipe");
    std::string echoed = fp ? slurp(fp) : "";
    expect(fp && ffmpegSpawnClose(fp, pid) == 0, "echo spawn exits 0");
    expect(echoed.find(payload) != std::string::npos, "metacharacters stay literal");
    expect(access(pwned.c_str(), F_OK) != 0, "echo argv does not run a shell");

    expect(ffmpegRunArgv({"/bin/true"}) == 0, "true exits 0");
    expect(ffmpegRunArgv({"/bin/false"}) != 0, "false exits nonzero");

    const char *requireFfmpeg = std::getenv("LUMIBAKE_REQUIRE_FFMPEG");
    bool haveFfmpeg = ffmpegRunArgv({"ffmpeg", "-hide_banner", "-loglevel", "error", "-version"}) == 0;
    if (requireFfmpeg && requireFfmpeg[0] != '\0') expect(haveFfmpeg, "ffmpeg is installed");
    if (haveFfmpeg) {
        const std::string wav = "/tmp/lumibake-src.wav";
        const std::string nasty = "/tmp/lumibake-in's;$(x)`id` file.wav";
        unlink(nasty.c_str());
        unlink(pwned.c_str());
        expect(ffmpegRunArgv({"ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-f", "lavfi", "-i",
                              "sine=frequency=440:duration=0.05", "-ac", "2", "-ar", "44100", wav}) == 0,
               "fixture wav encodes");
        expect(ffmpegRunArgv({"cp", wav, nasty}) == 0, "nasty filename copies");
        pid_t decodePid = -1;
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
        unlink(nasty.c_str());
        unlink(wav.c_str());
    }

    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_nvenc_gl.cpp");
    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/ffmpeg_exec.cpp");
    expectNoShellCalls(std::string(LUMIBAKE_SOURCE_DIR) + "/src/hud_art.cpp");
    std::string baker = readFile(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_nvenc_gl.cpp");
    expect(baker.find("ffmpegSpawnRead") != std::string::npos, "baker decodes through argv spawn");
    expect(baker.find("ffmpegRunArgv") != std::string::npos, "baker muxes through argv spawn");
    std::string helper = readFile(std::string(LUMIBAKE_SOURCE_DIR) + "/src/ffmpeg_exec.cpp");
    expect(helper.find("posix_spawnp") != std::string::npos, "helper uses posix_spawnp");

    if (failures) {
        std::fprintf(stderr, "%d ffmpeg exec tests failed\n", failures);
        return 1;
    }
    std::puts("ffmpeg exec tests ok");
    return 0;
}
