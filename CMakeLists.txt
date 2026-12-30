cmake_minimum_required(VERSION 3.16)
project(lumibake LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(LUMIBAKE_BUILD_BAKER "Build the GPU MilkDrop baker" ON)

add_library(playlist STATIC src/playlist.cpp)
target_include_directories(playlist PUBLIC src)

add_executable(test_playlist tests/test_playlist.cpp)
target_link_libraries(test_playlist PRIVATE playlist)

add_library(ffmpeg_exec STATIC src/ffmpeg_exec.cpp)
target_include_directories(ffmpeg_exec PUBLIC src)

add_library(hud_art STATIC src/hud_art.cpp)
target_include_directories(hud_art PUBLIC src)
target_link_libraries(hud_art PUBLIC ffmpeg_exec)

add_executable(test_hud_art tests/test_hud_art.cpp)
target_link_libraries(test_hud_art PRIVATE hud_art)

add_executable(test_ffmpeg_exec tests/test_ffmpeg_exec.cpp)
target_link_libraries(test_ffmpeg_exec PRIVATE ffmpeg_exec)
target_compile_definitions(test_ffmpeg_exec PRIVATE LUMIBAKE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
if(WIN32)
  add_executable(echo_arg tests/echo_arg.cpp)
  add_dependencies(test_ffmpeg_exec echo_arg)
  target_compile_definitions(test_ffmpeg_exec PRIVATE LUMIBAKE_ECHO_ARG="$<TARGET_FILE:echo_arg>")
endif()

add_library(hud_layout STATIC src/hud_layout.cpp)
target_include_directories(hud_layout PUBLIC src)
target_link_libraries(hud_layout PUBLIC playlist)

add_executable(test_hud_layout tests/test_hud_layout.cpp)
target_link_libraries(test_hud_layout PRIVATE hud_layout)

add_library(preset_deck STATIC src/preset_deck.cpp)
target_include_directories(preset_deck PUBLIC src)

add_executable(test_preset_deck tests/test_preset_deck.cpp)
target_link_libraries(test_preset_deck PRIVATE preset_deck)

add_library(frame_probe STATIC src/frame_probe.cpp)
target_include_directories(frame_probe PUBLIC src)

add_executable(test_frame_probe tests/test_frame_probe.cpp)
target_link_libraries(test_frame_probe PRIVATE frame_probe)

add_library(encode_settings STATIC src/encode_settings.cpp)
target_include_directories(encode_settings PUBLIC src)

add_executable(test_encode_settings tests/test_encode_settings.cpp)
target_link_libraries(test_encode_settings PRIVATE encode_settings)

enable_testing()
add_test(NAME playlist COMMAND test_playlist)
add_test(NAME hud_art COMMAND test_hud_art)
add_test(NAME ffmpeg_exec COMMAND test_ffmpeg_exec)
add_test(NAME hud_layout COMMAND test_hud_layout)
add_test(NAME preset_deck COMMAND test_preset_deck)
add_test(NAME frame_probe COMMAND test_frame_probe)
add_test(NAME encode_settings COMMAND test_encode_settings)

if(LUMIBAKE_BUILD_BAKER)
  set(PROJECTM4_ROOT "" CACHE PATH "projectM 4.2 install prefix")
  if(NOT PROJECTM4_ROOT AND DEFINED ENV{PROJECTM4_ROOT})
    set(PROJECTM4_ROOT "$ENV{PROJECTM4_ROOT}")
  endif()
  if(WIN32)
    if(NOT PROJECTM4_ROOT AND EXISTS "C:/Users/heavygee/Documents/lumibake-42-src/projectm-install/include/projectM-4/projectM.h")
      set(PROJECTM4_ROOT "C:/Users/heavygee/Documents/lumibake-42-src/projectm-install")
    endif()
    set(FREETYPE_ROOT "" CACHE PATH "FreeType install prefix")
    if(NOT FREETYPE_ROOT AND DEFINED ENV{FREETYPE_ROOT})
      set(FREETYPE_ROOT "$ENV{FREETYPE_ROOT}")
    endif()
    if(NOT FREETYPE_ROOT AND EXISTS "C:/Users/heavygee/Documents/lumibake-win/deps/freetype-install/include/freetype2/ft2build.h")
      set(FREETYPE_ROOT "C:/Users/heavygee/Documents/lumibake-win/deps/freetype-install")
    endif()
    find_path(PROJECTM_INCLUDE_DIR projectM-4/projectM.h
      HINTS ${PROJECTM4_ROOT}/include
      REQUIRED)
    find_library(PROJECTM_LIBRARY NAMES projectM-4 projectM
      HINTS ${PROJECTM4_ROOT}/lib
      REQUIRED)
    find_path(FREETYPE_INCLUDE_DIR ft2build.h
      HINTS ${FREETYPE_ROOT}/include/freetype2 ${FREETYPE_ROOT}/include
      REQUIRED)
    find_library(FREETYPE_LIBRARY NAMES freetype freetype.lib
      HINTS ${FREETYPE_ROOT}/lib
      REQUIRED)

    add_executable(lumibake
      src/pm_wgl.cpp
      src/pm_hud.cpp
    )
    target_link_libraries(lumibake PRIVATE ffmpeg_exec hud_layout hud_art preset_deck encode_settings frame_probe)
    target_include_directories(lumibake PRIVATE
      src
      ${PROJECTM_INCLUDE_DIR}
      ${FREETYPE_INCLUDE_DIR}
    )
    target_link_libraries(lumibake PRIVATE
      playlist
      ${PROJECTM_LIBRARY}
      ${FREETYPE_LIBRARY}
      opengl32
      gdi32
      user32
    )
    if(PROJECTM4_ROOT AND EXISTS "${PROJECTM4_ROOT}/bin/projectM-4.dll")
      add_custom_command(TARGET lumibake POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${PROJECTM4_ROOT}/bin/projectM-4.dll"
          "$<TARGET_FILE_DIR:lumibake>")
    endif()
    if(FREETYPE_ROOT AND EXISTS "${FREETYPE_ROOT}/bin/freetype.dll")
      add_custom_command(TARGET lumibake POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${FREETYPE_ROOT}/bin/freetype.dll"
          "$<TARGET_FILE_DIR:lumibake>")
    endif()
  else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FREETYPE REQUIRED freetype2)
    if(NOT PROJECTM4_ROOT AND EXISTS "/home/heavygee/opt/projectm-4.2/include/projectM-4/projectM.h")
      set(PROJECTM4_ROOT "/home/heavygee/opt/projectm-4.2")
    endif()
    find_path(PROJECTM_INCLUDE_DIR projectM-4/projectM.h
      HINTS ${PROJECTM4_ROOT}/include /usr/local/include /usr/include
      REQUIRED)
    find_library(PROJECTM_LIBRARY projectM-4
      HINTS ${PROJECTM4_ROOT}/lib /usr/local/lib /usr/lib
      REQUIRED)
    find_library(EGL_LIBRARY EGL REQUIRED)
    find_library(GL_LIBRARY GL REQUIRED)
    find_library(FREETYPE_LIBRARY freetype REQUIRED)

    set(NVENC_INCLUDE_DIR "" CACHE PATH "Directory that contains ffnvcodec/nvEncodeAPI.h")
    if(NOT NVENC_INCLUDE_DIR)
      if(EXISTS "/tmp/nv-codec-headers-13.0/include/ffnvcodec/nvEncodeAPI.h")
        set(NVENC_INCLUDE_DIR "/tmp/nv-codec-headers-13.0/include")
      endif()
    endif()
    if(NOT NVENC_INCLUDE_DIR)
      message(FATAL_ERROR "Set NVENC_INCLUDE_DIR to nv-codec-headers n13.0.19.0 include/")
    endif()

    add_executable(lumibake
      src/pm_nvenc_gl.cpp
      src/pm_hud.cpp
    )
    target_link_libraries(lumibake PRIVATE ffmpeg_exec hud_layout hud_art preset_deck encode_settings frame_probe)
    target_include_directories(lumibake PRIVATE
      src
      ${PROJECTM_INCLUDE_DIR}
      ${NVENC_INCLUDE_DIR}
      ${FREETYPE_INCLUDE_DIRS}
    )
    target_link_libraries(lumibake PRIVATE
      playlist
      ${PROJECTM_LIBRARY}
      ${EGL_LIBRARY}
      ${GL_LIBRARY}
      ${FREETYPE_LIBRARY}
      dl
    )
    if(PROJECTM4_ROOT)
      set_target_properties(lumibake PROPERTIES
        BUILD_RPATH "${PROJECTM4_ROOT}/lib"
        INSTALL_RPATH "${PROJECTM4_ROOT}/lib")
    endif()
  endif()
endif()
