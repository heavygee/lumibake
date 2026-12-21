#pragma once

#ifdef _WIN32
#include <cstdint>
using pid_t = std::intptr_t;
#else
#include <sys/types.h>
#endif

#include <cstdio>
#include <string>
#include <vector>

FILE *ffmpegSpawnRead(const std::vector<std::string> &args, pid_t *pidOut);
FILE *ffmpegSpawnWrite(const std::vector<std::string> &args, pid_t *pidOut);
int ffmpegSpawnClose(FILE *fp, pid_t pid);
int ffmpegRunArgv(const std::vector<std::string> &args);
std::string ffmpegBinary();
std::string ffprobeBinary();
