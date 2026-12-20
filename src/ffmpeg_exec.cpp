#include "ffmpeg_exec.h"

#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <vector>

extern char **environ;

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
    std::vector<std::string> args = argsIn;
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

int ffmpegSpawnClose(FILE *fp, pid_t pid) {
    if (fp) std::fclose(fp);
    return waitPid(pid);
}

int ffmpegRunArgv(const std::vector<std::string> &argsIn) {
    if (argsIn.empty()) return 127;
    std::vector<std::string> args = argsIn;
    auto argv = argvPtrs(args);
    pid_t pid = -1;
    int rc = posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);
    if (rc != 0) return 127;
    return waitPid(pid);
}
