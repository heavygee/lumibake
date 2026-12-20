#include "ffmpeg_exec.h"

#include <cstdio>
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

int main() {
    const std::string pwned = "/tmp/lumibake-ffmpeg-exec-pwned";
    unlink(pwned.c_str());

    pid_t pid = -1;
    const std::string payload = std::string("ok;touch ") + pwned + "$(touch " + pwned + ")";
    FILE *fp = ffmpegSpawnRead({"/bin/echo", payload}, &pid);
    expect(fp != nullptr, "echo spawn returns a pipe");
    std::string echoed = fp ? slurp(fp) : "";
    expect(fp && ffmpegSpawnClose(fp, pid) == 0, "echo spawn exits 0");
    expect(echoed.find(payload) != std::string::npos, "metacharacters stay literal");
    expect(access(pwned.c_str(), F_OK) != 0, "echo argv does not run a shell");

    expect(ffmpegRunArgv({"/bin/true"}) == 0, "true exits 0");
    expect(ffmpegRunArgv({"/bin/false"}) != 0, "false exits nonzero");

    if (ffmpegRunArgv({"ffmpeg", "-hide_banner", "-loglevel", "error", "-version"}) == 0) {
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
        expect(access(pwned.c_str(), F_OK) != 0, "decode argv does not run a shell");
        unlink(nasty.c_str());
        unlink(wav.c_str());
    }

    std::ifstream baker(std::string(LUMIBAKE_SOURCE_DIR) + "/src/pm_nvenc_gl.cpp");
    expect(bool(baker), "baker source is readable");
    std::string src((std::istreambuf_iterator<char>(baker)), std::istreambuf_iterator<char>());
    expect(src.find("popen(") == std::string::npos, "baker does not call popen");
    expect(src.find("std::system(") == std::string::npos, "baker does not call std::system");
    expect(src.find("ffmpegSpawnRead") != std::string::npos, "baker decodes through argv spawn");
    expect(src.find("ffmpegRunArgv") != std::string::npos, "baker muxes through argv spawn");

    if (failures) {
        std::fprintf(stderr, "%d ffmpeg exec tests failed\n", failures);
        return 1;
    }
    std::puts("ffmpeg exec tests ok");
    return 0;
}
