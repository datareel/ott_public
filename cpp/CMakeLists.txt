# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# CMake build for ott_public, the Open Trading Tools programs (C++17).
#
# Builds the vendored DataReel 7.5 library (3plibs/datareel, copied from ooa_prod; see 3plibs/datareel/VENDORED.txt)
# the same way ooa_prod builds it, then one directory per library or program as osa_prod lays them out: ott_engine
# (OOA's engine, copied from ooa_prod: docs/engine.md), ott_tools, ott_cli (cpp/bin/ott), and the tests.
#
#   cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
#   cmake --build cpp/build -j4
#   ctest --test-dir cpp/build --output-on-failure
#
# On the workstation, builds run at nice 10 with -j4 (the load rule). Binaries are built on each node and never
# committed. Phase 1 is virtual only: no broker, no keys.

cmake_minimum_required(VERSION 3.16)
project(ott_public CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(OTT_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bin" CACHE PATH "where the built programs go")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${OTT_BIN_DIR})
# Visual Studio builds several configurations: every one writes to cpp/bin (no Release/ or Debug/ subfolder)
foreach(cfg ${CMAKE_CONFIGURATION_TYPES})
  string(TOUPPER ${cfg} CFG)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG} ${OTT_BIN_DIR})
endforeach()
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../version.txt" OTT_VERSION LIMIT_COUNT 1)

# The compilers OTT supports (docs/PLAN.md section 12): GCC 11 or later (RHEL 9 and 10; no RHEL 8) and Visual
# Studio 2022 or later, 64-bit. OTT_WARN: each compiler's warning flags for OTT's own targets.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 11)
    message(FATAL_ERROR "OTT needs GCC 11 or later (found ${CMAKE_CXX_COMPILER_VERSION}; RHEL 8 is not supported)")
  endif()
  # No fused multiply-add: a replay gives the same answer bit for bit on every node (as ooa_prod)
  add_compile_options(-ffp-contract=off)
  set(OTT_WARN -Wall -Wextra)
elseif(MSVC)
  if(MSVC_VERSION LESS 1930)
    message(FATAL_ERROR "OTT needs Visual Studio 2022 (MSVC 19.30) or later (found ${MSVC_VERSION})")
  endif()
  if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "OTT builds 64-bit only: cmake -G \"Visual Studio 17 2022\" -A x64")
  endif()
  # UTF-8 source and execution character sets; precise floating point with no contraction (the -ffp-contract=off
  # of GCC: since Visual Studio 2022, /fp:precise makes no contractions unless /fp:contract is given; there is no
  # /fp:contract- switch); standard conformance; C++ exceptions; no deprecation noise for the C library; /bigobj (the
  # command line's one source holds every ported model's templates: over the default 65,535 sections)
  add_compile_options(/utf-8 /fp:precise /permissive- /EHsc /Zc:__cplusplus /bigobj)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
  set(OTT_WARN /W3)
  # The static MSVC runtime (/MT, the owner 12/09): every .exe needs only Windows system DLLs, no Visual C++ runtime to
  # install. Set before DataReel so that every library, PCRE2 and DataReel included, is built the same way; wxWidgets
  # must be built with it too, its own __FILE__ paths trimmed so the programs hold no build folder (build\msw: nmake
  # /f makefile.vc BUILD=release SHARED=0 TARGET_CPU=X64 RUNTIME_LIBS=static CFG=_trim_mt
  # "CXXFLAGS=/d1trimfile:<wx>" "CFLAGS=/d1trimfile:<wx>" -> -DwxWidgets_LIB_DIR=<wx>\lib\vc_x64_lib_trim_mt).
  # automate/windows/package_windows.ps1 checks each .exe with dumpbin /dependents and for build folders.
  option(OTT_STATIC_RUNTIME "Windows: link the static MSVC runtime (/MT)" ON)
  if(OTT_STATIC_RUNTIME)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-ffp-contract=off)
  set(OTT_WARN -Wall -Wextra)
else()
  message(WARNING "untested compiler ${CMAKE_CXX_COMPILER_ID}: OTT is built with GCC 11+ and Visual Studio 2022+")
endif()

# No build machine paths in the programs: __FILE__ (asserts, OpenSSL's error records, wxWidgets' debug checks) and
# debug info name the source as ott/..., the build folder as build/... and wxWidgets' headers as wxWidgets/...,
# never the folders of the machine that built them. ott_path_map(FROM TO [TARGET]): for every target, or one
# interface target (wxWidgets). GCC/Clang: -ffile-prefix-map; Visual Studio: /d1trimfile (trims the prefix from
# __FILE__), given in both slash forms since include paths can mix them.
get_filename_component(OTT_REPO_ROOT "${CMAKE_SOURCE_DIR}/.." ABSOLUTE)
function(ott_path_map from to)
  if(NOT from)
    return()
  endif()
  if(MSVC)
    file(TO_CMAKE_PATH "${from}" _fwd)
    file(TO_NATIVE_PATH "${_fwd}" _back)
    set(_opts "/d1trimfile:${_back}\\" "/d1trimfile:${_fwd}/")
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(_opts "-ffile-prefix-map=${from}=${to}")
  else()
    return()
  endif()
  if(ARGC GREATER 2)
    target_compile_options(${ARGV2} INTERFACE ${_opts})
  else()
    add_compile_options(${_opts})
  endif()
endfunction()
ott_path_map("${CMAKE_BINARY_DIR}" build)   # first: the build folder may sit inside the source tree
ott_path_map("${OTT_REPO_ROOT}" ott)

# DataReel 7.5: the 64-bit database engine and native types (the layout osa_prod and ooa_prod create databases with)
set(DATAREEL_64BIT_DATABASE ON CACHE BOOL "" FORCE)
set(DATAREEL_NATIVE_TYPES ON CACHE BOOL "" FORCE)
set(DATAREEL_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GXREPL_TEST_HOOKS OFF CACHE BOOL "" FORCE)
add_subdirectory(3plibs/datareel datareel EXCLUDE_FROM_ALL)
find_package(Threads REQUIRED)

# Header-only third party libraries (nlohmann/json 3.11.3, copied from ooa_prod)
add_library(ott_third_party INTERFACE)
target_include_directories(ott_third_party INTERFACE 3plibs/third_party)

# ---- ott_common: the platform layer (ott_common/platform: the only POSIX / Win32 calls in OTT) ----
add_library(ott_common STATIC ott_common/platform/platform.cpp)
target_include_directories(ott_common PUBLIC ott_common/platform)
target_compile_options(ott_common PRIVATE ${OTT_WARN})

# ---- ott_engine: OOA's engine (copied from ooa_prod; library names keep the ooa_ prefix and the code keeps
# namespace ooa; ott_engine/README.md and docs/engine.md name the source commit) ----
set(E ott_engine)
add_library(ooa_core STATIC ${E}/occ.cpp ${E}/contract.cpp ${E}/clock.cpp ${E}/event_queue.cpp ${E}/calendar.cpp
            ${E}/json_writer.cpp)
target_include_directories(ooa_core PUBLIC ${E})
target_compile_options(ooa_core PRIVATE ${OTT_WARN})

add_library(ooa_pricing STATIC ${E}/bsm.cpp ${E}/binomial.cpp ${E}/iv.cpp ${E}/inputs.cpp ${E}/vol_surface.cpp)
target_link_libraries(ooa_pricing PUBLIC ooa_core)
target_compile_options(ooa_pricing PRIVATE ${OTT_WARN})

add_library(ooa_marketdata STATIC ${E}/market_data.cpp ${E}/chain_store.cpp ${E}/quote_recorder.cpp)
target_link_libraries(ooa_marketdata PUBLIC ooa_pricing ott_third_party ott_common DataReel::datareel Threads::Threads)
target_compile_options(ooa_marketdata PRIVATE ${OTT_WARN})

add_library(ooa_trading STATIC ${E}/ledger.cpp ${E}/margin.cpp ${E}/portfolio_margin.cpp ${E}/analytics.cpp ${E}/ticket.cpp ${E}/orders.cpp
            ${E}/session.cpp ${E}/report.cpp ${E}/recovery.cpp)
target_link_libraries(ooa_trading PUBLIC ooa_marketdata ooa_pricing ott_third_party DataReel::datareel)
target_compile_options(ooa_trading PRIVATE ${OTT_WARN})

# ---- ott_utils: the standalone utilities (docs/PLAN.md section 8); the standard library and OOA's pricing only,
# no DataReel. ott-utils is the utilities' own small program. ----
add_library(ott_utils STATIC ott_utils/utils.cpp ott_utils/js_format.cpp)
target_include_directories(ott_utils PUBLIC ott_utils)
target_link_libraries(ott_utils PUBLIC ooa_pricing ott_third_party)   # nlohmann/json (header only): --json
target_compile_options(ott_utils PRIVATE ${OTT_WARN})
add_executable(ott-utils ott_utils/ott_utils_main.cpp)
target_link_libraries(ott-utils PRIVATE ott_utils)
target_compile_options(ott-utils PRIVATE ${OTT_WARN})

# ---- ott_keys: the standalone API key database (EPDB through epdb_auth_tool; no DataReel), and the optional
# password from a KMS, a vault or a command (unlock.cpp, through their own command line tools) ----
add_library(ott_keys STATIC ott_keys/keystore.cpp ott_keys/drsecrets.cpp ott_keys/unlock.cpp)
target_include_directories(ott_keys PUBLIC ott_keys)
target_link_libraries(ott_keys PUBLIC ott_common PRIVATE ott_third_party)
target_compile_options(ott_keys PRIVATE ${OTT_WARN})

# ---- ott_data: the data sources (HTTPS on DataReel's TLS, rate limits and retries, the fallback order, the bar
# cache on DataReel; docs/data_sources.md) ----
add_library(ott_data STATIC ott_data/http.cpp ott_data/sources.cpp ott_data/providers.cpp ott_data/providers_more.cpp ott_data/bar_cache.cpp
            ott_data/jobs.cpp ott_data/websocket.cpp ott_data/feeds.cpp)
target_include_directories(ott_data PUBLIC ott_data)
target_link_libraries(ott_data PUBLIC ooa_core ott_common ott_third_party DataReel::datareel)
target_compile_options(ott_data PRIVATE ${OTT_WARN})

# ---- ott_scans: the scan methods, ported one at a time with a parity test against their source (docs/scans.md):
# OCA's CIP indicators (oca_cip/, copied unchanged from oca_prod) on bars from ott_data ----
add_library(ott_scans INTERFACE)
target_include_directories(ott_scans INTERFACE ott_scans)
# oca_cip/ is oca_prod's code, unchanged: a system include, so OTT's -Wall -Wextra does not ask for edits to it
target_include_directories(ott_scans SYSTEM INTERFACE ott_scans/oca_cip)
# osa_sip/ is osa_prod's SIP run code (osa_sip_run, osa_core_eval, osa_managers), unchanged but for three stand-ins; osa_tam/ the TAM / FAM
# hold models (copied, a few stand-ins); osa_cone/ the SIP forecast cone model (copied unchanged)
target_include_directories(ott_scans SYSTEM INTERFACE ott_scans/osa_sip/osa_sip_run ott_scans/osa_sip/osa_core_eval
                           ott_scans/osa_sip/osa_sip_driver ott_scans/osa_tam ott_scans/osa_cone ott_scans/osa_patterns)
# GCC's -Wformat-truncation fires after inlining (past the system header rule) on oca_clock.h's date strings, which
# always fit: off for the code that uses ott_scans; so is -Wmaybe-uninitialized (std::optional<RegimeRead> in
# osa_sip, a known GCC 14 false positive inside <optional>)
target_compile_options(ott_scans INTERFACE $<$<CXX_COMPILER_ID:GNU>:-Wno-format-truncation -Wno-maybe-uninitialized>)
target_link_libraries(ott_scans INTERFACE ott_data ooa_core ott_third_party)
# OOA's options reads (ooa_options/: osa_signals and the flow read from ooa_prod, OOA's own code) and the manual
# options plan (options_plan.cpp; `ott options`)
add_library(ott_options STATIC ott_scans/ooa_options/osa_signals.cpp ott_scans/ooa_options/flow_read.cpp ott_scans/options_plan.cpp)
target_include_directories(ott_options PUBLIC ott_scans ott_scans/ooa_options)
target_link_libraries(ott_options PUBLIC ooa_pricing ooa_core ott_third_party)
target_compile_options(ott_options PRIVATE ${OTT_WARN})

# ---- ott_news: OSA's news items and ratings (ott_scans/osa_news, copied) and the news plan (ott_scans/news_run) ----
# PCRE2 (8 bit; the rules are Python re patterns, run with PCRE2 as osa_prod does). Linux: the system's libpcre2-8
# (pcre2-devel). Windows: built from source, -DOTT_PCRE2_SRC=DIR, else the copy wxWidgets carries
# (<wxWidgets_ROOT_DIR>/3rdparty/pcre).
if(WIN32)
  if(NOT OTT_PCRE2_SRC AND wxWidgets_ROOT_DIR)
    set(OTT_PCRE2_SRC "${wxWidgets_ROOT_DIR}/3rdparty/pcre")
  endif()
  if(NOT OTT_PCRE2_SRC OR NOT EXISTS "${OTT_PCRE2_SRC}/CMakeLists.txt")
    message(FATAL_ERROR "ott_news needs PCRE2's source: -DOTT_PCRE2_SRC=DIR (or -DwxWidgets_ROOT_DIR, its 3rdparty/pcre)")
  endif()
  set(PCRE2_BUILD_PCRE2_8 ON CACHE BOOL "" FORCE)
  set(PCRE2_BUILD_PCRE2_16 OFF CACHE BOOL "" FORCE)
  set(PCRE2_BUILD_PCRE2_32 OFF CACHE BOOL "" FORCE)
  set(PCRE2_BUILD_PCRE2GREP OFF CACHE BOOL "" FORCE)
  set(PCRE2_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(PCRE2_SUPPORT_JIT OFF CACHE BOOL "" FORCE)
  set(PCRE2_STATIC_RUNTIME OFF CACHE BOOL "" FORCE)
  set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
  set(BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
  add_subdirectory("${OTT_PCRE2_SRC}" "${CMAKE_CURRENT_BINARY_DIR}/pcre2" EXCLUDE_FROM_ALL)
  add_library(ott_pcre2 INTERFACE)
  target_link_libraries(ott_pcre2 INTERFACE pcre2-8-static)
  target_compile_definitions(ott_pcre2 INTERFACE PCRE2_STATIC)
else()
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(OTT_PCRE2 REQUIRED IMPORTED_TARGET libpcre2-8)
  add_library(ott_pcre2 INTERFACE)
  target_link_libraries(ott_pcre2 INTERFACE PkgConfig::OTT_PCRE2)
endif()
add_library(ott_news STATIC ott_scans/osa_news/news_items.cpp ott_scans/news_run.cpp)
target_include_directories(ott_news PUBLIC ott_scans ott_scans/osa_news)
target_link_libraries(ott_news PUBLIC ott_third_party ott_pcre2)
target_compile_options(ott_news PRIVATE ${OTT_WARN})

# ---- ott_tax: the tax tools (lots, wash sales, the estimate, harvesting, Form 8949; no DataReel) ----
add_library(ott_tax STATIC ott_tax/tax.cpp ott_tax/broker_exports.cpp ott_tax/harvest_risk.cpp)
target_include_directories(ott_tax PUBLIC ott_tax)
target_link_libraries(ott_tax PUBLIC ott_third_party)
target_compile_options(ott_tax PRIVATE ${OTT_WARN})

# ---- ott_manager: the process manager (schedules, the market clock, alerts and their channels; docs/manager.md) ----
add_library(ott_manager STATIC ott_manager/market_clock.cpp ott_manager/alert_router.cpp ott_manager/channels.cpp
            ott_manager/manager.cpp ott_manager/watchers.cpp)
target_include_directories(ott_manager PUBLIC ott_manager)
target_link_libraries(ott_manager PUBLIC ott_data ooa_core ott_third_party ott_common DataReel::datareel)
target_compile_options(ott_manager PRIVATE ${OTT_WARN})

# ---- ott_tools: the tools library (data folder, symbols, bars, screen, alerts, the virtual account) ----
add_library(ott_tools STATIC ott_tools/workspace.cpp ott_tools/market_views.cpp ott_tools/alerts.cpp
            ott_tools/virtual_account.cpp ott_tools/short_rules.cpp ott_tools/crypto_account.cpp)
target_include_directories(ott_tools PUBLIC ott_tools)
target_link_libraries(ott_tools PUBLIC ooa_trading ooa_marketdata ott_third_party ott_common)
target_compile_options(ott_tools PRIVATE ${OTT_WARN})

# ---- ott_review: the review tools (the round trips and what works; PLAN section 6) ----
add_library(ott_review STATIC ott_review/trades.cpp ott_review/picks.cpp ott_review/scoreboard.cpp ott_review/compare.cpp)
target_include_directories(ott_review PUBLIC ott_review)
target_link_libraries(ott_review PUBLIC ott_third_party ooa_core)
target_compile_options(ott_review PRIVATE ${OTT_WARN})

# ---- ott_broker: the broker adapters (Alpaca, Schwab, Webull, Coinbase), the switches and the risk gate (PLAN
# sections 7 and 8); ott_sign: the platform layer's ES256 signature (OpenSSL through DataReel on Linux, CNG on
# Windows) ----
add_library(ott_sign STATIC ott_common/platform/sign.cpp)
target_include_directories(ott_sign PUBLIC ott_common/platform)
target_compile_options(ott_sign PRIVATE ${OTT_WARN})
if(WIN32)
  target_link_libraries(ott_sign PRIVATE bcrypt)
else()
  target_link_libraries(ott_sign PRIVATE DataReel::datareel)
endif()
add_library(ott_broker STATIC ott_broker/crypto.cpp ott_broker/broker.cpp ott_broker/alpaca.cpp ott_broker/schwab.cpp
            ott_broker/webull.cpp ott_broker/coinbase.cpp ott_broker/risk.cpp)
target_include_directories(ott_broker PUBLIC ott_broker)
target_link_libraries(ott_broker PUBLIC ott_third_party ooa_core ott_common ott_sign DataReel::datareel)
target_compile_options(ott_broker PRIVATE ${OTT_WARN})

# ---- the OTT icon (share/icons; cpp/ott_icon): the .exe resource on Windows, built into the wx windows, the GNOME
# menu entry and its icon theme sizes (the install rules at the end) ----
set(OTT_SHARE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../share")
if(WIN32)
  set(OTT_ICO "${OTT_SHARE_DIR}/icons/ott.ico")
  configure_file(ott_icon/ott.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/ott.rc" @ONLY)
  set(OTT_RC "${CMAKE_CURRENT_BINARY_DIR}/generated/ott.rc")
  configure_file(ott_icon/ott_monitor.rc.in "${CMAKE_CURRENT_BINARY_DIR}/generated/ott_monitor.rc" @ONLY)
  set(OTT_WX_RC "${CMAKE_CURRENT_BINARY_DIR}/generated/ott_monitor.rc")   # the wx windows: the icon and wx's manifest
endif()

# ---- ott_cli: the command line (cpp/bin/ott) ----
add_executable(ott ott_cli/ott_cli.cpp ott_cli/manager_cmd.cpp ott_cli/settings_cmd.cpp ott_cli/review_cmd.cpp ott_cli/broker_cmd.cpp ott_cli/tax_more_cmd.cpp ott_cli/feed_cmd.cpp ${OTT_RC})
target_link_libraries(ott PRIVATE ott_tools ott_utils ott_keys ott_data ott_scans ott_options ott_news ott_tax ott_manager ott_review ott_broker)
target_compile_definitions(ott PRIVATE OTT_VERSION="${OTT_VERSION}" OTT_SOURCE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/../data")
target_compile_options(ott PRIVATE ${OTT_WARN})

# ---- ott_monitor: the process manager's window (C++ wxWidgets 3.3; docs/manager.md) ----
# Linux: the static wxWidgets build (-DOTT_WX_CONFIG=/path/to/wx-config, else
# ~/3plibs/wxWidgets-3.3.4_epdb_rhel<N>/bin/wx-config), else the system's wxWidgets 3.2+. Windows: find_package with
# -DwxWidgets_ROOT_DIR=E:\3plibs\wxWidgets-3.3.4. Without wxWidgets the window is skipped (the CLI and the manager
# build without it).
set(OTT_WX_CONFIG "" CACHE FILEPATH "wx-config of the static wxWidgets build for the C++ windows (Linux)")
if(NOT WIN32 AND NOT OTT_WX_CONFIG)
  if(EXISTS /etc/os-release)
    file(STRINGS /etc/os-release _ott_ver REGEX "^VERSION_ID=")
  endif()
  string(REGEX MATCH "[0-9]+" _ott_major "${_ott_ver}")
  set(_ott_wx "$ENV{HOME}/3plibs/wxWidgets-3.3.4_epdb_rhel${_ott_major}/bin/wx-config")
  if(EXISTS "${_ott_wx}")
    set(OTT_WX_CONFIG "${_ott_wx}" CACHE FILEPATH "" FORCE)
  endif()
endif()
set(_ott_wx_ok OFF)
if(OTT_WX_CONFIG)
  # the wx build's own folder as its prefix (<prefix>/bin/wx-config): a build copied here still finds its files
  get_filename_component(_wx_bin "${OTT_WX_CONFIG}" DIRECTORY)
  get_filename_component(_wx_prefix "${_wx_bin}" DIRECTORY)
  execute_process(COMMAND ${OTT_WX_CONFIG} --prefix=${_wx_prefix} --static=yes --cxxflags core,base
                  OUTPUT_VARIABLE _wx_cxx OUTPUT_STRIP_TRAILING_WHITESPACE)
  execute_process(COMMAND ${OTT_WX_CONFIG} --prefix=${_wx_prefix} --static=yes --libs core,base
                  OUTPUT_VARIABLE _wx_libs OUTPUT_STRIP_TRAILING_WHITESPACE)
  separate_arguments(_wx_cxx UNIX_COMMAND "${_wx_cxx}")
  separate_arguments(_wx_libs UNIX_COMMAND "${_wx_libs}")
  add_library(ott_wx INTERFACE)
  target_compile_options(ott_wx INTERFACE ${_wx_cxx})
  target_link_libraries(ott_wx INTERFACE ${_wx_libs})
  ott_path_map("${_wx_prefix}" wxWidgets ott_wx)
  set(_ott_wx_ok ON)
else()
  find_package(wxWidgets 3.2 QUIET COMPONENTS core base)
  if(wxWidgets_FOUND AND MSVC AND OTT_STATIC_RUNTIME AND NOT wxWidgets_LIB_DIR MATCHES "_mt$")
    message(FATAL_ERROR "OTT_STATIC_RUNTIME (/MT) needs wxWidgets built with RUNTIME_LIBS=static CFG=_mt "
                        "(-DwxWidgets_LIB_DIR=<wx>\\lib\\vc_x64_lib_mt), not ${wxWidgets_LIB_DIR}; or -DOTT_STATIC_RUNTIME=OFF")
  endif()
  if(wxWidgets_FOUND)
    add_library(ott_wx INTERFACE)
    target_include_directories(ott_wx SYSTEM INTERFACE ${wxWidgets_INCLUDE_DIRS})
    target_compile_definitions(ott_wx INTERFACE ${wxWidgets_DEFINITIONS} $<$<CONFIG:Debug>:${wxWidgets_DEFINITIONS_DEBUG}>)
    target_compile_options(ott_wx INTERFACE ${wxWidgets_CXX_FLAGS})
    target_link_libraries(ott_wx INTERFACE ${wxWidgets_LIBRARIES})
    if(wxWidgets_ROOT_DIR)
      ott_path_map("${wxWidgets_ROOT_DIR}" wxWidgets ott_wx)
    endif()
    set(_ott_wx_ok ON)
  endif()
endif()
if(_ott_wx_ok)
  # the icon PNGs as byte arrays (ott_icon_png.h in the build folder) for cpp/ott_icon/ott_icon.h
  include(ott_icon/ott_icon_embed.cmake)
  ott_icon_embed("${OTT_SHARE_DIR}/icons/png" "${CMAKE_CURRENT_BINARY_DIR}/generated/ott_icon_png.h"
                 16 20 22 24 32 40 48 64 96 128 256)
  add_library(ott_icon INTERFACE)
  target_include_directories(ott_icon INTERFACE ott_icon "${CMAKE_CURRENT_BINARY_DIR}/generated")
  target_link_libraries(ott_icon INTERFACE ott_wx)
  # NOTICE in the program for the windows' "About / Legal notices" (GPL section 7(b): keep the notices)
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../NOTICE" _ott_notice)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../NOTICE")
  set(_ott_notice_h "// Generated from NOTICE by cpp/CMakeLists.txt: do not edit.\n#pragma once\nstatic const char *const OTT_NOTICE_TEXT = R\"ott_notice(${_ott_notice})ott_notice\";\n")
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/ott_notice.h" CONTENT "${_ott_notice_h}" @ONLY)
  add_executable(ott_monitor WIN32 ott_monitor/ott_monitor.cpp ${OTT_WX_RC})
  target_include_directories(ott_monitor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
  target_compile_definitions(ott_monitor PRIVATE OTT_VERSION="${OTT_VERSION}")
  target_link_libraries(ott_monitor PRIVATE ott_manager ott_tools ott_wx ott_icon)
  if(MSVC)   # the manifest comes from wx.rc (ott_monitor.rc.in), not the linker
    target_link_options(ott_monitor PRIVATE /MANIFEST:NO)
  endif()
  if(NOT WIN32)   # GTK's headers for --snapshot (the window's own pixels)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(OTT_GTK3 QUIET gtk+-3.0)
      if(OTT_GTK3_FOUND)
        target_include_directories(ott_monitor SYSTEM PRIVATE ${OTT_GTK3_INCLUDE_DIRS})
        target_compile_definitions(ott_monitor PRIVATE OTT_HAVE_GTK3)
      endif()
    endif()
  endif()
  message(STATUS "OTT window: ott_monitor (wxWidgets ${OTT_WX_CONFIG}${wxWidgets_VERSION_STRING})")

  # ---- ott_gui: what the phase 3 windows share (cpp/ott_gui: osamon's look through ooa_prod, the snapshot, the
  # `ott ... --json` runner) ----
  add_library(ott_gui STATIC ott_gui/gui_common.cpp ott_gui/view_common.cpp)
  target_include_directories(ott_gui PUBLIC ott_gui)
  target_link_libraries(ott_gui PUBLIC ott_wx ott_icon ott_common ott_third_party)
  target_compile_definitions(ott_gui PRIVATE OTT_VERSION="${OTT_VERSION}")
  target_compile_options(ott_gui PRIVATE ${OTT_WARN})
  if(OTT_GTK3_FOUND)
    target_include_directories(ott_gui SYSTEM PRIVATE ${OTT_GTK3_INCLUDE_DIRS})
    target_compile_definitions(ott_gui PRIVATE OTT_HAVE_GTK3)
  endif()

  # A phase 3 window: ott_window(<name> <sources>) -> cpp/bin/<name> with the icon, the manifest and NOTICE
  function(ott_window name)
    add_executable(${name} WIN32 ${ARGN} ${OTT_WX_RC})
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_compile_definitions(${name} PRIVATE OTT_VERSION="${OTT_VERSION}")
    target_link_libraries(${name} PRIVATE ott_gui)
    if(MSVC)   # the manifest from wx.rc; main() (the options are read before wx starts) in a WIN32 program
      target_link_options(${name} PRIVATE /MANIFEST:NO /ENTRY:mainCRTStartup)
    endif()
    set(OTT_WINDOWS ${OTT_WINDOWS} ${name} PARENT_SCOPE)
  endfunction()

  # ---- ott_launcher: the tiles that start the OTT windows (cpp/ott_launcher; ooa_prod's, from osa_prod's) ----
  ott_window(ott_launcher ott_launcher/ott_launcher.cpp)
  target_include_directories(ott_launcher PRIVATE ott_launcher)
  ott_window(ott_chart ott_chart/ott_chart.cpp)
  ott_window(ott_scanner ott_scanner/ott_scanner.cpp)
  ott_window(ott_plan ott_plan/ott_plan.cpp)
  ott_window(ott_cockpit ott_cockpit/ott_cockpit.cpp)
  ott_window(ott_positions ott_positions/ott_positions.cpp)
  ott_window(ott_ticket ott_ticket/ott_ticket.cpp)
  ott_window(ott_chain ott_chain/ott_chain.cpp)
  ott_window(ott_vol ott_vol/ott_vol.cpp)
  ott_window(ott_watch ott_watch/ott_watch.cpp)
  ott_window(ott_headlines ott_headlines/ott_headlines.cpp)
  ott_window(ott_alerts ott_alerts/ott_alerts.cpp)
  ott_window(ott_journal ott_journal/ott_journal.cpp)
  ott_window(ott_trades ott_trades/ott_trades.cpp)
  ott_window(ott_flow ott_flow/ott_flow.cpp)
  ott_window(ott_taxes ott_taxes/ott_taxes.cpp)
  ott_window(ott_utilities ott_utilities/ott_utilities.cpp)
  ott_window(ott_settings ott_settings/ott_settings.cpp)
  # phase 4: review and learning
  ott_window(ott_scoreboard ott_scoreboard/ott_scoreboard.cpp)
  ott_window(ott_replay ott_replay/ott_replay.cpp)
  # phases 5 and 6: the broker accounts
  ott_window(ott_brokers ott_brokers/ott_brokers.cpp)
  message(STATUS "OTT windows: ${OTT_WINDOWS}")
else()
  message(STATUS "OTT window skipped: no wxWidgets (set OTT_WX_CONFIG, or wxWidgets_ROOT_DIR on Windows)")
endif()

# ---- ott_selftest: DataReel 7.5 and ott_common work on this node (cpp/bin/ott_selftest; as osa_selftest) ----
add_executable(ott_selftest ott_selftest/ott_selftest.cpp)
target_link_libraries(ott_selftest PRIVATE ooa_marketdata ott_common DataReel::datareel)
target_compile_options(ott_selftest PRIVATE ${OTT_WARN})

# ---- tests: each library's tests/ folder (the self-contained runner ott_engine/tests/test_main.h, from ooa_prod),
# and the command line test automate/tests/run_ott_cli_tests.sh ----
enable_testing()
function(ott_test name src)
  add_executable(${name} ${src})
  target_include_directories(${name} PRIVATE ott_engine/tests)
  target_link_libraries(${name} PRIVATE ott_tools ooa_trading ooa_pricing ooa_core ott_third_party ott_common)
  target_compile_options(${name} PRIVATE ${OTT_WARN})
  set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
  add_test(NAME ${name} COMMAND ${name})
endfunction()
# The engine's own tests, copied from ooa_prod with the engine
foreach(t test_occ test_event_queue test_calendar test_pricing test_store test_ledger test_trading test_golden
         test_margin test_datareel)
  ott_test(${t} ott_engine/tests/${t}.cpp)
endforeach()
# OTT's own engine tests
ott_test(test_portfolio_margin ott_engine/tests/test_portfolio_margin.cpp)
ott_test(test_tools ott_tools/tests/test_tools.cpp)
ott_test(test_trade_types ott_tools/tests/test_trade_types.cpp)
ott_test(test_platform ott_common/tests/test_platform.cpp)
add_executable(test_review ott_review/tests/test_review.cpp)
target_link_libraries(test_review PRIVATE ott_review)
target_compile_options(test_review PRIVATE ${OTT_WARN})
set_target_properties(test_review PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_review COMMAND test_review)
add_executable(test_broker ott_broker/tests/test_broker.cpp)
target_link_libraries(test_broker PRIVATE ott_broker)
target_compile_options(test_broker PRIVATE ${OTT_WARN})
set_target_properties(test_broker PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_broker COMMAND test_broker)
# The utilities' test links only ott_utils (the standard library and OOA's pricing): no DataReel, as ott-utils
add_executable(test_utils ott_utils/tests/test_utils.cpp)
target_include_directories(test_utils PRIVATE ott_engine/tests)
target_link_libraries(test_utils PRIVATE ott_utils)
target_compile_options(test_utils PRIVATE ${OTT_WARN})
set_target_properties(test_utils PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_utils COMMAND test_utils)
# ott-utils against the OSA site's own calculator code (needs node; skipped when it is not installed)
find_program(OTT_NODE node)
if(OTT_NODE)
  add_test(NAME test_utils_parity COMMAND ${OTT_NODE} ${CMAKE_CURRENT_SOURCE_DIR}/../automate/tests/utils_parity.js
           $<TARGET_FILE:ott-utils>)
endif()
# The key database on a scratch EPDB database (skipped when epdb_auth_tool is not installed)
add_executable(test_keys ott_keys/tests/test_keys.cpp)
target_include_directories(test_keys PRIVATE ott_engine/tests)
target_link_libraries(test_keys PRIVATE ott_keys ott_third_party)
target_compile_options(test_keys PRIVATE ${OTT_WARN})
set_target_properties(test_keys PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_keys COMMAND test_keys)
set_tests_properties(test_keys PROPERTIES SKIP_RETURN_CODE 77)
# The process manager: the market clock, the alert router and channels (fake transport and notifier), the scheduler
# with fake jobs and a fake clock, in a scratch folder
add_executable(test_manager ott_manager/tests/test_manager.cpp)
target_include_directories(test_manager PRIVATE ott_engine/tests)
target_link_libraries(test_manager PRIVATE ott_manager)
target_compile_options(test_manager PRIVATE ${OTT_WARN})
set_target_properties(test_manager PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_manager COMMAND test_manager)
# The tax tools against the repo's data/tax tables
add_executable(test_tax ott_tax/tests/test_tax.cpp)
target_include_directories(test_tax PRIVATE ott_engine/tests)
target_link_libraries(test_tax PRIVATE ott_tax)
target_compile_options(test_tax PRIVATE ${OTT_WARN})
set_target_properties(test_tax PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_tax COMMAND test_tax ${CMAKE_CURRENT_SOURCE_DIR}/../data)
# The data sources offline (a fake transport; no network)
add_executable(test_data ott_data/tests/test_data.cpp)
target_include_directories(test_data PRIVATE ott_engine/tests)
target_link_libraries(test_data PRIVATE ott_data)
target_compile_options(test_data PRIVATE ${OTT_WARN})
set_target_properties(test_data PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_data COMMAND test_data)
# The scan methods against their sources' own output (automate/tests/fixtures)
add_executable(test_scans ott_scans/tests/test_scans.cpp)
target_include_directories(test_scans PRIVATE ott_engine/tests ../automate/tests/parity)
target_link_libraries(test_scans PRIVATE ott_scans ott_options ott_news)
target_compile_options(test_scans PRIVATE ${OTT_WARN})
set_target_properties(test_scans PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
add_test(NAME test_scans COMMAND test_scans ${CMAKE_CURRENT_SOURCE_DIR}/../automate/tests/fixtures)
add_test(NAME test_selftest COMMAND ott_selftest)
# test_cli: the ott command line end to end in a scratch data folder (never osa_data / oca_data / ooa_data)
# (a POSIX shell script: on Windows it runs from Git Bash or WSL by hand until the PowerShell twin is written)
if(NOT WIN32)
  # test_portability: no POSIX-only or Win32-only call outside cpp/ott_common/platform
  add_test(NAME test_portability COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../automate/tests/run_portability_check.sh
           ${CMAKE_CURRENT_SOURCE_DIR}/..)
  add_test(NAME test_cli COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../automate/tests/run_ott_cli_tests.sh $<TARGET_FILE:ott>)
  # test_docs: the manual is current, the command reference covers every command and option, every example runs
  # and prints what its page shows, no trademark wording (automate/docs/check_docs.sh; PLAN.md phase 8)
  add_test(NAME test_docs COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../automate/docs/check_docs.sh $<TARGET_FILE:ott>)
endif()
if(TARGET ott_launcher)   # the launcher's configuration, no window; HOME (USERPROFILE) is a scratch folder
  add_executable(test_launcher ott_launcher/tests/test_launcher.cpp)
  target_include_directories(test_launcher PRIVATE ott_launcher ott_engine/tests)
  target_link_libraries(test_launcher PRIVATE ott_common)
  target_compile_options(test_launcher PRIVATE ${OTT_WARN})
  set_target_properties(test_launcher PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests)
  set(_ott_lh "${CMAKE_CURRENT_BINARY_DIR}/tests/launcher_home")
  file(MAKE_DIRECTORY "${_ott_lh}")
  add_test(NAME test_launcher COMMAND test_launcher $<TARGET_FILE:ott>)
  set_tests_properties(test_launcher PROPERTIES ENVIRONMENT "HOME=${_ott_lh};USERPROFILE=${_ott_lh}")
  find_program(OTT_MUTTER mutter)
  if(NOT WIN32 AND OTT_MUTTER)   # every window opens and draws, in a headless mutter (automate/tests)
    add_test(NAME test_windows COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../automate/tests/run_window_snapshots.sh ${OTT_BIN_DIR})
  endif()
endif()

# ---- install (cmake --install cpp/build --prefix DIR): the programs, and on Linux the GNOME menu entry with the
# icon theme sizes (DIR/share/icons/hicolor/<n>x<n>/apps/ott.png and scalable/apps/ott.svg). The packages (after
# phase 3) build on these rules. ----
include(GNUInstallDirs)
install(TARGETS ott ott-utils RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# what ott reads at run time, found from the program's folder as <bin>/../share/ott (ott_cli.cpp python_dir,
# repo_data_dir; the launcher's example config): the tax tables, the sources' defaults, the Yahoo helper
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../data/" DESTINATION ${CMAKE_INSTALL_DATADIR}/ott/data PATTERN "README.md" EXCLUDE)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../python/ott_yahoo" DESTINATION ${CMAKE_INSTALL_DATADIR}/ott/python
        PATTERN "README.md" EXCLUDE PATTERN "__pycache__" EXCLUDE)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE" "${CMAKE_CURRENT_SOURCE_DIR}/../NOTICE" "${CMAKE_CURRENT_SOURCE_DIR}/../COPYING.LESSER"
              "${CMAKE_CURRENT_SOURCE_DIR}/../THIRD_PARTY_NOTICES.txt" DESTINATION ${CMAKE_INSTALL_DATADIR}/ott/licenses)
# the documentation (PLAN.md phase 8): the manual as HTML (docs/html, built by automate/docs/build_docs.py; `ott docs`
# opens it), the runnable examples and their output, the screenshots, and the Markdown reference
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../docs/" DESTINATION ${CMAKE_INSTALL_DATADIR}/ott/docs
        FILES_MATCHING PATTERN "*.md" PATTERN "*.html" PATTERN "*.css" PATTERN "*.js" PATTERN "*.svg" PATTERN "*.png"
        PATTERN "*.sh" PATTERN "*.ps1" PATTERN "*.txt")
# the AI agent files (AGENTS.md, llms.txt, llms-full.txt; their guides are docs/ai above), beside docs/ so their
# relative links (docs/ai/...) still resolve
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/../AGENTS.md" "${CMAKE_CURRENT_SOURCE_DIR}/../llms.txt"
              "${CMAKE_CURRENT_SOURCE_DIR}/../llms-full.txt" DESTINATION ${CMAKE_INSTALL_DATADIR}/ott)
if(TARGET ott_monitor)
  install(TARGETS ott_monitor ${OTT_WINDOWS} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES "${OTT_SHARE_DIR}/ott_launcher.example.cfg" DESTINATION ${CMAKE_INSTALL_DATADIR}/ott)
endif()
if(NOT WIN32)
  # ott_add_path: each user runs it once to put this bin folder on their PATH (share/ott_add_path.sh)
  install(PROGRAMS "${OTT_SHARE_DIR}/ott_add_path.sh" RENAME ott_add_path DESTINATION ${CMAKE_INSTALL_BINDIR})
  foreach(n 16 22 24 32 48 64 96 128 256 512)
    install(FILES "${OTT_SHARE_DIR}/icons/png/ott-icon-${n}.png" RENAME ott.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${n}x${n}/apps)
  endforeach()
  install(FILES "${OTT_SHARE_DIR}/icons/ott-icon.svg" RENAME ott.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
  if(TARGET ott_monitor)
    install(FILES "${OTT_SHARE_DIR}/applications/ott_monitor.desktop" "${OTT_SHARE_DIR}/applications/ott_launcher.desktop"
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  endif()
  install(FILES "${OTT_SHARE_DIR}/applications/ott_docs.desktop" DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
