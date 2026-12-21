#include "ffmpeg_exec.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <unordered_map>
#else
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

static std::string envOrEmpty(const char *name) {
    const char *raw = std::getenv(name);
    return raw && raw[0] ? std::string(raw) : std::string();
}

static std::string dirnameOf(const std::string &path) {
    const auto slash = path.find_last_of("/\\");
    if (slash == std::string::npos) return {};
    return path.substr(0, slash);
}

static std::string joinPath(const std::string &dir, const std::string &name) {
    if (dir.empty()) return name;
    const char sep =
#ifdef _WIN32
        '\\';
#else
        '/';
#endif
    if (dir.back() == '/' || dir.back() == '\\') return dir + name;
    return dir + sep + name;
}

static bool fileExists(const std::string &path) {
#ifdef _WIN32
    const DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
#else
    return access(path.c_str(), X_OK) == 0;
#endif
}

static std::string withExe(const std::string &name) {
#ifdef _WIN32
    if (name.size() >= 4) {
        const std::string tail = name.substr(name.size() - 4);
        if (tail == ".exe" || tail == ".EXE") return name;
    }
    return name + ".exe";
#else
    return name;
#endif
}

std::string ffmpegBinary() {
    const std::string fromEnv = envOrEmpty("LUMIBAKE_FFMPEG");
    if (!fromEnv.empty()) return fromEnv;
    return "ffmpeg";
}

std::string ffprobeBinary() {
    const std::string fromEnv = envOrEmpty("LUMIBAKE_FFPROBE");
    if (!fromEnv.empty()) return fromEnv;
    const std::string ffmpeg = envOrEmpty("LUMIBAKE_FFMPEG");
    if (!ffmpeg.empty()) {
        const std::string sibling = joinPath(dirnameOf(ffmpeg), withExe("ffprobe"));
        if (fileExists(sibling)) return sibling;
    }
    return "ffprobe";
}

static std::vector<std::string> rewriteArgs(const std::vector<std::string> &argsIn) {
    std::vector<std::string> args = argsIn;
    if (args.empty()) return args;
    const std::string &exe = args[0];
    if (exe == "ffmpeg" || exe == "ffmpeg.exe") args[0] = ffmpegBinary();
    if (exe == "ffprobe" || exe == "ffprobe.exe") args[0] = ffprobeBinary();
    return args;
}

#ifdef _WIN32

static std::unordered_map<pid_t, HANDLE> gProcHandles;

static std::wstring widen(const std::string &s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring out(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), n);
    return out;
}

static std::string winQuote(const std::string &arg) {
    if (!arg.empty() && arg.find_first_of(" \t\n\v\"") == std::string::npos) return arg;
    std::string out = "\"";
    for (size_t i = 0; i < arg.size(); ++i) {
        size_t slashes = 0;
        while (i < arg.size() && arg[i] == '\\') {
            ++slashes;
            ++i;
        }
        if (i == arg.size()) {
            out.append(slashes * 2, '\\');
            break;
        }
        if (arg[i] == '"') {
            out.append(slashes * 2 + 1, '\\');
            out.push_back('"');
        } else {
            out.append(slashes, '\\');
            out.push_back(arg[i]);
        }
    }
    out.push_back('"');
    return out;
}

static std::wstring commandLine(const std::vector<std::string> &args) {
    std::string joined;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i) joined.push_back(' ');
        joined += winQuote(args[i]);
    }
    return widen(joined);
}

static std::string resolveExe(const std::string &name) {
    if (name.find_first_of("/\\") != std::string::npos) return name;
    char found[MAX_PATH];
    const DWORD n = SearchPathA(nullptr, name.c_str(), ".exe", MAX_PATH, found, nullptr);
    if (n > 0 && n < MAX_PATH) return found;
    return name;
}

static FILE *handleToFile(HANDLE h, const char *mode) {
    const int flags = (mode[0] == 'r') ? _O_RDONLY : _O_WRONLY;
    const int fd = _open_osfhandle(reinterpret_cast<std::intptr_t>(h), flags | _O_BINARY);
    if (fd < 0) {
        CloseHandle(h);
        return nullptr;
    }
    FILE *fp = _fdopen(fd, mode);
    if (!fp) _close(fd);
    return fp;
}

static int waitHandle(HANDLE proc) {
    if (!proc) return 127;
    WaitForSingleObject(proc, INFINITE);
    DWORD code = 127;
    GetExitCodeProcess(proc, &code);
    CloseHandle(proc);
    return static_cast<int>(code);
}

static bool spawnProcess(const std::vector<std::string> &argsIn, HANDLE stdIn, HANDLE stdOut, HANDLE *procOut,
                         pid_t *pidOut) {
    std::vector<std::string> args = rewriteArgs(argsIn);
    if (args.empty() || !procOut) return false;
    args[0] = resolveExe(args[0]);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = stdIn ? stdIn : GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = stdOut ? stdOut : GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi{};
    std::wstring cmd = commandLine(args);
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    const BOOL ok = CreateProcessW(widen(args[0]).c_str(), buf.data(), nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok) return false;
    CloseHandle(pi.hThread);
    *procOut = pi.hProcess;
    if (pidOut) *pidOut = static_cast<pid_t>(pi.dwProcessId);
    return true;
}

FILE *ffmpegSpawnRead(const std::vector<std::string> &argsIn, pid_t *pidOut) {
    if (argsIn.empty() || pidOut == nullptr) return nullptr;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE readPipe = nullptr, writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 1 << 20)) return nullptr;
    if (!SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return nullptr;
    }
    HANDLE proc = nullptr;
    pid_t pid = 0;
    if (!spawnProcess(argsIn, nullptr, writePipe, &proc, &pid)) {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return nullptr;
    }
    CloseHandle(writePipe);
    FILE *fp = handleToFile(readPipe, "rb");
    if (!fp) {
        waitHandle(proc);
        return nullptr;
    }
    gProcHandles[pid] = proc;
    *pidOut = pid;
    return fp;
}

FILE *ffmpegSpawnWrite(const std::vector<std::string> &argsIn, pid_t *pidOut) {
    if (argsIn.empty() || pidOut == nullptr) return nullptr;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE readPipe = nullptr, writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 8 << 20)) return nullptr;
    if (!SetHandleInformation(writePipe, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return nullptr;
    }
    HANDLE proc = nullptr;
    pid_t pid = 0;
    if (!spawnProcess(argsIn, readPipe, nullptr, &proc, &pid)) {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return nullptr;
    }
    CloseHandle(readPipe);
    FILE *fp = handleToFile(writePipe, "wb");
    if (!fp) {
        waitHandle(proc);
        return nullptr;
    }
    setvbuf(fp, nullptr, _IONBF, 0);
    gProcHandles[pid] = proc;
    *pidOut = pid;
    return fp;
}

int ffmpegSpawnClose(FILE *fp, pid_t pid) {
    if (fp) std::fclose(fp);
    auto it = gProcHandles.find(pid);
    if (it == gProcHandles.end()) return 127;
    HANDLE proc = it->second;
    gProcHandles.erase(it);
    return waitHandle(proc);
}

int ffmpegRunArgv(const std::vector<std::string> &argsIn) {
    if (argsIn.empty()) return 127;
    HANDLE proc = nullptr;
    if (!spawnProcess(argsIn, nullptr, nullptr, &proc, nullptr)) return 127;
    return waitHandle(proc);
}

#else

static std::vector<char *> argvPtrs(std::vector<std::string> &args) {
    std::vector<char *> ptrs;
    ptrs.reserve(args.size() + 1);
    for (auto &arg : args) ptrs.push_back(arg.data());
    ptrs.push_back(nullptr);
    return ptrs;
}

static int waitPid(pid_t pid) {
    int status = 0;
    pid_t rc;
    do {
        rc = waitpid(pid, &status, 0);
    } while (rc < 0 && errno == EINTR);
    if (rc < 0) return 127;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 127;
}

FILE *ffmpegSpawnRead(const std::vector<std::string> &argsIn, pid_t *pidOut) {
    if (argsIn.empty() || pidOut == nullptr) return nullptr;
    std::vector<std::string> args = rewriteArgs(argsIn);
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) != 0) return nullptr;

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        close(fds[0]);
        close(fds[1]);
        return nullptr;
    }
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);

    auto argv = argvPtrs(args);
    pid_t pid = -1;
    int rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    if (rc != 0) {
        close(fds[0]);
        return nullptr;
    }
    FILE *fp = fdopen(fds[0], "r");
    if (!fp) {
        close(fds[0]);
        waitPid(pid);
        return nullptr;
    }
    *pidOut = pid;
    return fp;
}

FILE *ffmpegSpawnWrite(const std::vector<std::string> &argsIn, pid_t *pidOut) {
    if (argsIn.empty() || pidOut == nullptr) return nullptr;
    std::vector<std::string> args = rewriteArgs(argsIn);
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) != 0) return nullptr;

    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions) != 0) {
        close(fds[0]);
        close(fds[1]);
        return nullptr;
    }
    posix_spawn_file_actions_adddup2(&actions, fds[0], STDIN_FILENO);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);

    auto argv = argvPtrs(args);
    pid_t pid = -1;
    int rc = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[0]);
    if (rc != 0) {
        close(fds[1]);
        return nullptr;
    }
    FILE *fp = fdopen(fds[1], "w");
    if (!fp) {
        close(fds[1]);
        waitPid(pid);
        return nullptr;
    }
    *pidOut = pid;
    return fp;
}

int ffmpegSpawnClose(FILE *fp, pid_t pid) {
    if (fp) std::fclose(fp);
    return waitPid(pid);
}

int ffmpegRunArgv(const std::vector<std::string> &argsIn) {
    if (argsIn.empty()) return 127;
    std::vector<std::string> args = rewriteArgs(argsIn);
    auto argv = argvPtrs(args);
    pid_t pid = -1;
    int rc = posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);
    if (rc != 0) return 127;
    return waitPid(pid);
}

#endif
