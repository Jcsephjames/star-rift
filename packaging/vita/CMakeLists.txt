cmake_minimum_required(VERSION 3.16)
project(RiftWars LANGUAGES C CXX)
include("${VITASDK}/share/vita.cmake" REQUIRED)

get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(ray "${CMAKE_CURRENT_BINARY_DIR}/raylib/src")
set(sdl "${VITASDK}/arm-vita-eabi/include/SDL2")
add_library(raylib STATIC
    "${ray}/rcore.c" "${ray}/rshapes.c" "${ray}/rtextures.c" "${ray}/rtext.c"
    "${ray}/rmodels.c" "${ray}/utils.c" "${ray}/raudio.c")
target_include_directories(raylib PUBLIC "${ray}" PRIVATE "${sdl}")
target_compile_definitions(raylib PRIVATE VITA PLATFORM_VITA GRAPHICS_API_OPENGL_ES2)
target_compile_options(raylib PRIVATE -O3 -Wno-incompatible-pointer-types -Wno-pointer-sign)

file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${root}/src/*.cpp")
add_executable(RiftWars "${root}/main.cpp" ${sources})
target_compile_features(RiftWars PRIVATE cxx_std_17)
target_compile_options(RiftWars PRIVATE -O2 -fstack-usage)
set(vita_metadata_space "${CMAKE_CURRENT_SOURCE_DIR}/metadata-space.ld")
target_link_options(RiftWars PRIVATE "LINKER:-T,${vita_metadata_space}")
set_property(TARGET RiftWars APPEND PROPERTY LINK_DEPENDS "${vita_metadata_space}")
target_compile_definitions(RiftWars PRIVATE STAR_RIFT_RELEASE=1 STAR_RIFT_VITA=1)
if(PLAYTEST_BUILD_ID)
    set_source_files_properties("${root}/src/gameplay/playtestLog.cpp" PROPERTIES
        COMPILE_DEFINITIONS "PLAYTEST_BUILD_ID=\"${PLAYTEST_BUILD_ID}\"")
endif()
target_include_directories(RiftWars PRIVATE
    "${root}/header/core" "${root}/header/gameplay" "${root}/header/meta" "${root}/header/ui")
target_link_libraries(RiftWars PRIVATE raylib -Wl,--start-group SDL2 vitaGL vitashark
    SceShaccCgExt SceShaccCg_stub stdc++ mathneon OpenSLES m c taihen_stub
    SceAppMgr_stub SceCtrl_stub SceKernelDmacMgr_stub SceGxm_stub SceCommonDialog_stub
    SceLibKernel_stub SceAudio_stub SceTouch_stub SceHid_stub SceMotion_stub
    SceSysmodule_stub SceIofilemgr_stub SceNetCtl_stub SceNet_stub SceDisplay_stub
    SceAppUtil_stub SceAudioIn_stub ScePower_stub SceProcessmgr_stub SceIme_stub -Wl,--end-group)
vita_create_self(eboot.bin RiftWars)
