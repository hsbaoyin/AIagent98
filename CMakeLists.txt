cmake_minimum_required(VERSION 3.15)
project(AIagent98 C)

if(NOT WIN32)
    message(FATAL_ERROR "AIagent98 targets Win32; use MinGW or MSVC on Windows.")
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

file(GLOB_RECURSE AGENT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
list(FILTER AGENT_SOURCES EXCLUDE REGEX "/(main|main_gui|tlsprobe)\\.c$")
file(GLOB_RECURSE BEARSSL_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/third_party/bearssl/src/*.c")

add_library(agent98_core STATIC
    ${AGENT_SOURCES}
    third_party/cjson/cJSON.c
    ${BEARSSL_SOURCES}
)

target_include_directories(agent98_core PUBLIC
    src
    src/core
    src/agent
    src/net
    src/gui
    third_party/cjson
    third_party/bearssl/inc
    third_party/bearssl/src
)

target_compile_definitions(agent98_core PUBLIC CJSON_HIDE_SYMBOLS)

if(MSVC)
    target_compile_options(agent98_core PRIVATE /W3)
else()
    # -Wall on the whole source set (including vendored BearSSL/cJSON) was
    # measured at ~14 GCC warnings and no errors, which is reviewable, so keep
    # the warnings visible instead of silencing them with -w.
    target_compile_options(agent98_core PRIVATE -Wall)
endif()

# ole32: RichEdit keeps an inline emoji picture as an OLE object, so the
# transcript needs OLE up and an IRichEditOleCallback (see emoji_ui.c).
target_link_libraries(agent98_core PUBLIC ws2_32 advapi32 user32 gdi32 comdlg32 ole32)

add_executable(a98 src/main.c)
target_link_libraries(a98 PRIVATE agent98_core)

add_executable(agent98 WIN32 src/gui/main_gui.c src/gui/gui.rc)
# comctl32: InitCommonControls for the status bar; shell32: ShellExecuteA
# for the "Open workspace" button (same libs the Watcom link file adds).
target_link_libraries(agent98 PRIVATE agent98_core comctl32 shell32)

# Host-side unit smoke test (see tests/test_tools.c).
add_executable(test_tools tests/test_tools.c)
target_link_libraries(test_tools PRIVATE agent98_core)

# Emoji pack pipeline: fold/expand round trip, asset location and the BMP
# asset contract, plus a dialog probe that builds IDD_EMOJI without showing it
# (see tests/test_emoji.c).  gui.rc is compiled in so the template exists.
add_executable(test_emoji tests/test_emoji.c src/gui/gui.rc)
target_link_libraries(test_emoji PRIVATE agent98_core comctl32)

add_executable(tlsprobe src/tlsprobe.c)
target_link_libraries(tlsprobe PRIVATE agent98_core)

if(MINGW)
    # Keep the host build usable on modern Windows while the shipped target is Win9x.
    target_link_options(a98 PRIVATE -static)
    target_link_options(agent98 PRIVATE -static)
    target_link_options(tlsprobe PRIVATE -static)

    # NOTE (audit): MinGW `windres` has a known bug splitting `-I"<path with
    # space>"` internally and passing `agent/src` to `cc1`.  If the source
    # directory path contains a space, build in a no-space directory OR use a
    # Windows 8.3 short-name path for the source root (e.g. `WIN9XA~1`).  The
    # shipped OpenWatcom build (`build_ow.cmd`) is unaffected (uses `INCLUDE`).
endif()
