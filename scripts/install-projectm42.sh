#!/usr/bin/env bash
# Build unreleased projectM 4.2 from GitHub master. The official frame-time API
# lives there until 4.2.0 is released. Default prefix keeps distro projectM 3.
set -euo pipefail
PREFIX="${PROJECTM4_ROOT:-/home/heavygee/opt/projectm-4.2}"
SRC="${PROJECTM4_SRC:-/home/heavygee/src/projectm}"
REF="${PROJECTM4_REF:-master}"

if [[ ! -d "${SRC}/.git" ]]; then
  git clone --recursive https://github.com/projectM-visualizer/projectm.git "${SRC}"
fi
git -C "${SRC}" fetch --tags origin
git -C "${SRC}" checkout "${REF}"
if [[ "${REF}" == "master" ]]; then
  git -C "${SRC}" pull --ff-only origin master
fi
git -C "${SRC}" submodule update --init --recursive
cmake -S "${SRC}" -B "${SRC}/build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="${PREFIX}" \
  -DENABLE_SDL_UI=OFF \
  -DBUILD_TESTING=OFF
cmake --build "${SRC}/build" -j"$(nproc)"
cmake --install "${SRC}/build"
echo "installed projectM $(git -C "${SRC}" rev-parse HEAD) into ${PREFIX}"
grep -n projectm_set_frame_time "${PREFIX}/include/projectM-4/parameters.h"
