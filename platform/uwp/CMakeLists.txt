# Xbox One (Dev Mode) / Windows 10+ UWP build: two separate apps, NBA JAM and NBA JAM T.E.
#
#   cmake -S platform/uwp -B build/uwp -G "Visual Studio 17 2022" -A x64 ^
#         -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0
#   cmake --build build/uwp --config Release
#
# See platform/uwp/README.md (and .github/workflows/xbox-uwp.yml, which also makes the
# signed .appx packages).
cmake_minimum_required(VERSION 3.21)
# oldest Windows / Xbox OS the packages install on (otherwise VS writes the SDK version into the
# manifest's TargetDeviceFamily MinVersion). 17763 = 1809; the *FromApp file functions need 16299.
set(CMAKE_VS_WINDOWS_TARGET_PLATFORM_MIN_VERSION "10.0.17763.0" CACHE STRING "")
project(NBAJamRecompUWP CXX C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "WindowsStore")
  message(FATAL_ERROR "Configure with -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0")
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(NBAJAM_APP_VERSION "1.0.0.0" CACHE STRING "Package version (a.b.c.0)")
set(NBAJAM_PUBLISHER "CN=NBAJamRecomp" CACHE STRING "Package publisher (must match the signing certificate subject)")
# C++20 only on our own targets: SDL's WinRT sources are C++/CX (/ZW), which rejects /std:c++20

# ---------------- SDL2 (static, WinRT backend: Direct3D 11, WASAPI, Windows.Gaming.Input) --------
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_SDL2MAIN ON CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
  URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(SDL2)

# ---------------- emulation core (shared by both apps) ----------------
set(CORE_SRC
  ${ROOT}/src/emu/emu.cpp
  ${ROOT}/src/mame/cpu/tms34010/tms34010.cpp ${ROOT}/src/mame/cpu/tms34010/34010dsm.cpp
  ${ROOT}/src/mame/cpu/m6809/m6809.cpp ${ROOT}/src/mame/cpu/m6809/6x09dasm.cpp
  ${ROOT}/src/mame/cpu/adsp2100/adsp2100.cpp ${ROOT}/src/mame/cpu/adsp2100/2100dasm.cpp
  ${ROOT}/src/mame/sound/okiadpcm.cpp
  ${ROOT}/src/mame/ymfm/ymfm_opm.cpp ${ROOT}/src/mame/ymfm/ymfm_misc.cpp ${ROOT}/src/mame/ymfm/ymfm_adpcm.cpp ${ROOT}/src/mame/ymfm/ymfm_ssg.cpp
  ${ROOT}/src/board/midway_video.cpp ${ROOT}/src/board/williams_adpcm.cpp ${ROOT}/src/board/tunit.cpp
  ${ROOT}/src/board/dcs.cpp ${ROOT}/src/board/wunit.cpp)
add_library(nbacore STATIC ${CORE_SRC} ${ROOT}/src/third_party/miniz/miniz.c)
target_compile_features(nbacore PUBLIC cxx_std_20)
target_include_directories(nbacore PUBLIC ${ROOT}/src/emu ${ROOT}/src/mame ${ROOT}/src/board ${ROOT}/src/third_party/miniz)
target_compile_definitions(nbacore PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_compile_options(nbacore PUBLIC $<$<COMPILE_LANGUAGE:CXX>:/bigobj /utf-8 /Zc:__cplusplus /EHsc> /wd4244 /wd4267 /wd4146 /wd4018 /wd4805 /wd4800)

# entry point, compiled as C++/CX (/ZW, which does not support C++20)
add_library(uwpmain OBJECT ${ROOT}/src/app/uwp_main.cpp)
set_target_properties(uwpmain PROPERTIES CXX_STANDARD 17)
target_compile_options(uwpmain PRIVATE /ZW /EHsc)
target_link_libraries(uwpmain PRIVATE SDL2::SDL2-static)

# ---------------- one app package per game ----------------
# nbajam_uwp_app(<target> <game id> <display name> <package name> <tile colour> <fixed product GUID>)
function(nbajam_uwp_app TGT GAME_ID DISPLAY PKG_NAME BGCOLOR PHONE_ID)
  set(ASSET_DIR ${CMAKE_CURRENT_SOURCE_DIR}/assets/${GAME_ID})
  set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/${TGT})
  set(APP_DISPLAY_NAME "${DISPLAY}")
  set(APP_PACKAGE_NAME "${PKG_NAME}")
  set(APP_BGCOLOR "${BGCOLOR}")
  set(APP_PHONE_ID "${PHONE_ID}")
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/Package.appxmanifest.in ${GEN_DIR}/Package.appxmanifest @ONLY)

  set(ASSETS
    ${ASSET_DIR}/StoreLogo.png ${ASSET_DIR}/Square44x44Logo.png ${ASSET_DIR}/Square150x150Logo.png
    ${ASSET_DIR}/Wide310x150Logo.png ${ASSET_DIR}/SplashScreen.png)
  set_property(SOURCE ${ASSETS} PROPERTY VS_DEPLOYMENT_CONTENT 1)
  set_property(SOURCE ${ASSETS} PROPERTY VS_DEPLOYMENT_LOCATION "Assets")

  add_executable(${TGT} WIN32
    ${ROOT}/src/app/main.cpp ${ROOT}/src/app/games.cpp ${ROOT}/src/app/romload.cpp
    ${ROOT}/src/app/netplay.cpp ${ROOT}/src/app/gl_present.cpp $<TARGET_OBJECTS:uwpmain>
    ${GEN_DIR}/Package.appxmanifest ${ASSETS})
  target_include_directories(${TGT} PRIVATE ${ROOT}/src/app)
  target_compile_definitions(${TGT} PRIVATE NBAJAM_SINGLE_GAME="${GAME_ID}" NBAJAM_APP_TITLE="${DISPLAY}")
  target_link_libraries(${TGT} PRIVATE nbacore SDL2::SDL2-static ws2_32)
  set_target_properties(${TGT} PROPERTIES
    OUTPUT_NAME ${TGT}
    VS_GLOBAL_AppxPackage true
    VS_GLOBAL_AppxBundle Never
    VS_GLOBAL_UapAppxPackageBuildMode SideloadOnly
    VS_GLOBAL_AppxPackageDir ${CMAKE_BINARY_DIR}/AppPackages/${TGT}/)
endfunction()

nbajam_uwp_app(NBAJam   nbajam   "NBA JAM"                    "NBAJamRecomp.NBAJam"   "#1a0a3c" "255ff711-849b-44e5-977d-11933d75c4ec")
nbajam_uwp_app(NBAJamTE nbajamte "NBA JAM Tournament Edition" "NBAJamRecomp.NBAJamTE" "#3c0a0a" "ab12e2cd-86e0-43ca-887c-56445b0943b5")
