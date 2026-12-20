#pragma once

#include <sys/types.h>

#include <cstdio>
#include <string>
#include <vector>

FILE *ffmpegSpawnRead(const std::vector<std::string> &args, pid_t *pidOut);
int ffmpegSpawnClose(FILE *fp, pid_t pid);
int ffmpegRunArgv(const std::vector<std::string> &args);
