cmake_minimum_required(VERSION 3.24)
project(loader LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
add_compile_options(/GS /Zc:threadSafeInit- /permissive- /nologo)
add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)

# A manually mapped x86 image cannot register stack-based SEH handlers. Keep
# C++ EH out of the 32-bit targets so STL allocation failures do not raise an
# exception that the x86 dispatcher will reject.
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/EHs-c->")
  add_compile_definitions(_HAS_EXCEPTIONS=0)
  # Manual-mapped x86 images cannot use SafeSEH; no handler table is emitted.
  add_link_options(/SAFESEH:NO)
endif()
add_link_options("$<$<CONFIG:Release>:/DEBUG:NONE>")

option(YTXW_AMICE_GATE "Link Clang 20 + amice gate objects" OFF)
option(YTXW_BUILD_RUNTIME_DEV "Build the offline developer runtime" ON)

# Owner-provisioned SPKI pins and Ed25519 keys. Release builds pass the
# generated directory (or the real host/provisioned_keys.h is picked up by
# __has_include). The header is gitignored; build-release.ps1 enforces it.
set(TITAN_PROVISIONED_KEYS_DIR "" CACHE PATH "Directory containing provisioned_keys.h")
set(TITAN_PROVISIONED_KEYS_HEADER "" CACHE FILEPATH "Explicit provisioned_keys.h path")
if(TITAN_PROVISIONED_KEYS_HEADER)
  get_filename_component(TITAN_PROVISIONED_KEYS_DIR "${TITAN_PROVISIONED_KEYS_HEADER}" DIRECTORY)
endif()
if(TITAN_PROVISIONED_KEYS_DIR)
  include_directories(BEFORE "${TITAN_PROVISIONED_KEYS_DIR}")
endif()

set(YTXW_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ytxWatch")
if(NOT EXISTS "${YTXW_DIR}/include/ytxw/ytxw_seed.h")
  message(FATAL_ERROR "ytxWatch checkout not found at ${YTXW_DIR}")
endif()

# ---------------------------------------------------------------------------
# ytxWatch static libraries compiled from source so every build links one
# generated seed. Release builds point ytxw_gate at the Amice objects.
# ---------------------------------------------------------------------------
set(YTXW_GATE_SOURCES
  ${YTXW_DIR}/src/gate/gate_stamp.c
  ${YTXW_DIR}/src/gate/gate_wire.c
  ${YTXW_DIR}/src/gate/ed25519_x25519.c)

if(YTXW_AMICE_GATE)
  if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(YTXW_AMICE_GATE_DIR "gate-x86")
  else()
    set(YTXW_AMICE_GATE_DIR "gate-x64")
  endif()
  set(YTXW_AMICE_GATE_OBJECTS
    ${YTXW_DIR}/amice-out/${YTXW_AMICE_GATE_DIR}/gate_stamp.obj
    ${YTXW_DIR}/amice-out/${YTXW_AMICE_GATE_DIR}/gate_wire.obj
    ${YTXW_DIR}/amice-out/${YTXW_AMICE_GATE_DIR}/ed25519_x25519.obj)
  foreach(obj IN LISTS YTXW_AMICE_GATE_OBJECTS)
    if(NOT EXISTS "${obj}")
      message(FATAL_ERROR "Missing Amice object ${obj}; run scripts/build-gate.ps1 -Arch x86")
    endif()
  endforeach()
  add_library(ytxw_gate STATIC ${YTXW_AMICE_GATE_OBJECTS})
  set_source_files_properties(${YTXW_AMICE_GATE_OBJECTS} PROPERTIES
    EXTERNAL_OBJECT TRUE GENERATED TRUE)
  set_target_properties(ytxw_gate PROPERTIES LINKER_LANGUAGE C)
else()
  add_library(ytxw_gate STATIC ${YTXW_GATE_SOURCES})
  set_target_properties(ytxw_gate PROPERTIES LINKER_LANGUAGE C)
endif()
target_include_directories(ytxw_gate PUBLIC ${YTXW_DIR}/include ${YTXW_DIR}/src)
target_link_libraries(ytxw_gate PUBLIC bcrypt)

set(YTXW_CORE_SOURCES
  ${YTXW_DIR}/src/common/registry_string.cpp
  ${YTXW_DIR}/src/common/wow64_gate.cpp
  ${YTXW_DIR}/src/crypto/bcrypt_primitives.cpp
  ${YTXW_DIR}/src/crypto/cng_device_key.cpp
  ${YTXW_DIR}/src/crypto/dpapi_blob.cpp
  ${YTXW_DIR}/src/hwid/profile_normalize.cpp
  ${YTXW_DIR}/src/hwid/smbios_disk.cpp
  ${YTXW_DIR}/src/hwid/diag_ctx.cpp
  ${YTXW_DIR}/src/net/mini_json.cpp
  ${YTXW_DIR}/src/net/envelope_stream.cpp
  ${YTXW_DIR}/src/net/init_blob.cpp
  ${YTXW_DIR}/src/net/doh_resolver.cpp
  ${YTXW_DIR}/src/net/pinned_winhttp.cpp
  ${YTXW_DIR}/src/net/wss_client.cpp
  ${YTXW_DIR}/src/net/loader_client.cpp
  ${YTXW_DIR}/src/runtime/runtime_api.cpp
  ${YTXW_DIR}/src/watch/antidebug.cpp
  ${YTXW_DIR}/src/watch/integrity.cpp
  ${YTXW_DIR}/src/watch/forensic_probes.cpp
  ${YTXW_DIR}/src/watch/voter.cpp
  ${YTXW_DIR}/src/watch/watcher.cpp
  ${YTXW_DIR}/src/mapper/pe_resolver.cpp
  ${YTXW_DIR}/src/mapper/unwind_fix.cpp
  ${YTXW_DIR}/src/mapper/image_registry.cpp
  ${YTXW_DIR}/src/mapper/ntdll_imports.cpp
  ${YTXW_DIR}/src/mapper/manual_mapper.cpp
  ${YTXW_DIR}/src/mapper/export_snapshot.cpp
  ${YTXW_DIR}/src/mapper/panic_teardown.cpp)

add_library(ytxw_core STATIC ${YTXW_CORE_SOURCES})
target_include_directories(ytxw_core PUBLIC ${YTXW_DIR}/include ${YTXW_DIR}/src)
target_link_libraries(ytxw_core PUBLIC bcrypt ncrypt crypt32 advapi32 iphlpapi winhttp ytxw_gate)

set(YTXW_STUB_SOURCES
  ${YTXW_DIR}/src/crypto/bcrypt_primitives.cpp
  ${YTXW_DIR}/src/crypto/dpapi_blob.cpp
  ${YTXW_DIR}/src/common/registry_string.cpp
  ${YTXW_DIR}/src/net/mini_json.cpp
  ${YTXW_DIR}/src/net/doh_resolver.cpp
  ${YTXW_DIR}/src/net/pinned_winhttp.cpp
  ${YTXW_DIR}/src/net/envelope_stream.cpp
  ${YTXW_DIR}/src/mapper/pe_resolver.cpp
  ${YTXW_DIR}/src/mapper/unwind_fix.cpp
  ${YTXW_DIR}/src/mapper/image_registry.cpp
  ${YTXW_DIR}/src/mapper/ntdll_imports.cpp
  ${YTXW_DIR}/src/mapper/manual_mapper.cpp
  ${YTXW_DIR}/src/mapper/export_snapshot.cpp
  ${YTXW_DIR}/src/mapper/panic_teardown.cpp)

add_library(ytxw_stub STATIC ${YTXW_STUB_SOURCES})
target_include_directories(ytxw_stub PUBLIC ${YTXW_DIR}/include ${YTXW_DIR}/src)
target_link_libraries(ytxw_stub PUBLIC bcrypt crypt32 winhttp ytxw_gate)

# ytxWatch sources build clean at /W4. The ported runtime keeps its original
# warning posture and is built at /W0 so the dev gate is quiet by contract.
target_compile_options(ytxw_gate PRIVATE /W4 /wd4701)
target_compile_options(ytxw_core PRIVATE /W4)
target_compile_options(ytxw_stub PRIVATE /W4)

# ---------------------------------------------------------------------------
# Shared host flow (stage-1 delivery): device auth, release check, session,
# envelope stream, manual map.
# ---------------------------------------------------------------------------
add_library(host_flow STATIC host/loader_flow.cpp)
target_include_directories(host_flow PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/host
  ${YTXW_DIR}/include
  ${YTXW_DIR}/src)
target_link_libraries(host_flow PUBLIC ytxw_core user32 gdi32)

# ---------------------------------------------------------------------------
# Target 1: plain on-disk RTSS plugin stub. Links only ytxw_stub plus USER32
# for the activation hotkey and message loop.
# ---------------------------------------------------------------------------
add_library(rtss-stub SHARED
  rtss-stub/stub.cpp
  rtss-stub/rtss-stub.def)
target_include_directories(rtss-stub PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/host)
target_link_libraries(rtss-stub PRIVATE ytxw_stub user32)
set_target_properties(rtss-stub PROPERTIES
  OUTPUT_NAME "rtss-stub"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin")

# ---------------------------------------------------------------------------
# Target 2: mapped stage-1 loader.
# ---------------------------------------------------------------------------
add_library(stage1-loader SHARED
  stage1-loader/stage1.cpp)
target_include_directories(stage1-loader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/host)
target_link_libraries(stage1-loader PRIVATE host_flow ytxw_core user32)
set_target_properties(stage1-loader PROPERTIES
  OUTPUT_NAME "provider"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin")

# ---------------------------------------------------------------------------
# Target 3: standalone external-only loader.
# ---------------------------------------------------------------------------
add_executable(standalone-loader WIN32
  standalone-loader/standalone.cpp)
target_include_directories(standalone-loader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/host)
target_link_libraries(standalone-loader PRIVATE host_flow ytxw_core)
set_target_properties(standalone-loader PROPERTIES
  OUTPUT_NAME "TitanLoader"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin")

# ---------------------------------------------------------------------------
# Target 5: one-time enroller. Brand-free Win32 dialog, plain MSVC, /MT.
# ---------------------------------------------------------------------------
add_executable(installer WIN32
  installer/setup.cpp
  installer/shield.cpp)
set_target_properties(installer PROPERTIES
  OUTPUT_NAME "LoaderSetup"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin")
# One UAC prompt up front so the plugin copy into the RTSS tree succeeds.
target_link_options(installer PRIVATE
  "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
target_include_directories(installer PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/host
  ${YTXW_DIR}/include
  ${YTXW_DIR}/src)
target_link_libraries(installer PRIVATE host_flow ytxw_core comctl32 shell32 comdlg32 advapi32 user32)

# The plugin is embedded in LoaderSetup.exe and authenticated by SHA-256 before
# it is written. The digest header and the RCDATA resource are generated from
# the rtss-stub build output, so a swapped loose DLL never reaches Program Files.
set(RTSS_STUB_DLL "${CMAKE_BINARY_DIR}/bin/rtss-stub.dll")
set(TITAN_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${TITAN_GENERATED_DIR}")
file(TO_CMAKE_PATH "${RTSS_STUB_DLL}" RTSS_STUB_DLL_CMAKE)
set(RTSS_STUB_RC "${TITAN_GENERATED_DIR}/rtss_stub_resource.rc")
file(WRITE "${RTSS_STUB_RC}" "101 RCDATA \"${RTSS_STUB_DLL_CMAKE}\"\n")
set_source_files_properties("${RTSS_STUB_RC}" PROPERTIES
  OBJECT_DEPENDS "${RTSS_STUB_DLL}")

set(RTSS_STUB_DIGEST_H "${TITAN_GENERATED_DIR}/rtss_stub_digest.h")
add_custom_command(
  OUTPUT "${RTSS_STUB_DIGEST_H}"
  COMMAND ${CMAKE_COMMAND}
    "-DINPUT=${RTSS_STUB_DLL}"
    "-DOUTPUT=${RTSS_STUB_DIGEST_H}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/scripts/plugin_digest.cmake"
  DEPENDS rtss-stub
  VERBATIM)
add_custom_target(rtss_stub_digest DEPENDS "${RTSS_STUB_DIGEST_H}")
add_dependencies(rtss_stub_digest rtss-stub)
add_dependencies(installer rtss_stub_digest rtss-stub)
target_sources(installer PRIVATE "${RTSS_STUB_RC}" "${RTSS_STUB_DIGEST_H}")
set_source_files_properties("${RTSS_STUB_DIGEST_H}" PROPERTIES
  GENERATED TRUE HEADER_FILE_ONLY TRUE)
target_include_directories(installer PRIVATE "${TITAN_GENERATED_DIR}")

# Manual-map gate used by scripts/build-release.ps1. Kept outside bin/ so the
# release scan only sees shipping artifacts.
add_executable(rtss_map_smoke "${YTXW_DIR}/tests/rtss_map_smoke.cpp")
target_link_libraries(rtss_map_smoke PRIVATE ytxw_core)
set_target_properties(rtss_map_smoke PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  add_executable(wow64_gate_test tests/wow64_gate_test.cpp)
  target_link_libraries(wow64_gate_test PRIVATE ytxw_core)
  set_target_properties(wow64_gate_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")
endif()

# ---------------------------------------------------------------------------
# Target 4: hardened runtime Stage-2 DLL.
# ---------------------------------------------------------------------------
set(RUNTIME_SOURCES runtime/entry.cpp)
file(GLOB_RECURSE RUNTIME_MENU_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/overlay/menu/*.cpp")
file(GLOB_RECURSE RUNTIME_IMGUI_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps/imgui/*.cpp")

add_library(titan_runtime_core STATIC ${RUNTIME_MENU_SOURCES} ${RUNTIME_IMGUI_SOURCES})
target_include_directories(titan_runtime_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps/imgui
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps
  ${CMAKE_CURRENT_SOURCE_DIR}/host
  ${YTXW_DIR}/include
  ${YTXW_DIR}/src)
target_link_libraries(titan_runtime_core PUBLIC
  ytxw_core d3d11 dxgi dcomp dwmapi dwrite ole32 winmm advapi32 user32 gdi32)
target_compile_options(titan_runtime_core PRIVATE /W0)

add_library(titan-runtime SHARED runtime/entry.cpp)
target_include_directories(titan-runtime PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps/imgui
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps
  ${CMAKE_CURRENT_SOURCE_DIR}/host
  ${YTXW_DIR}/include
  ${YTXW_DIR}/src)
target_link_libraries(titan-runtime PRIVATE titan_runtime_core)
target_compile_options(titan-runtime PRIVATE /W0)
set_target_properties(titan-runtime PROPERTIES
  OUTPUT_NAME "runtime"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
  RUNTIME_OUTPUT_DIRECTORY_DEV "${CMAKE_BINARY_DIR}/bin")

if(YTXW_BUILD_RUNTIME_DEV)
  add_library(ytxw_core_dev STATIC ${YTXW_CORE_SOURCES})
  target_include_directories(ytxw_core_dev PUBLIC ${YTXW_DIR}/include ${YTXW_DIR}/src)
  target_compile_definitions(ytxw_core_dev PUBLIC CLIENT_DEV_LOCAL=1)
  target_link_libraries(ytxw_core_dev PUBLIC bcrypt ncrypt crypt32 advapi32 iphlpapi winhttp ytxw_gate)
  target_compile_options(ytxw_core_dev PRIVATE /W4)

  # Dev-only host-flow loopback test: a dev build of the host flow accepts
  # plain HTTP so the in-process mock server can exercise the real two-challenge
  # device flow, CreateSession hashes, and envelope verification.
  add_library(host_flow_dev STATIC host/loader_flow.cpp)
  target_include_directories(host_flow_dev PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/host
    ${YTXW_DIR}/include
    ${YTXW_DIR}/src)
  target_compile_definitions(host_flow_dev PUBLIC CLIENT_DEV_LOCAL=1)
  target_link_libraries(host_flow_dev PUBLIC ytxw_core_dev user32 gdi32)

  add_executable(host_flow_smoke tests/host_flow_smoke.cpp)
  target_include_directories(host_flow_smoke PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/host
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime
    ${YTXW_DIR}/include
    ${YTXW_DIR}/src)
  target_link_libraries(host_flow_smoke PRIVATE host_flow_dev ytxw_core_dev ws2_32)
  set_target_properties(host_flow_smoke PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")

  add_library(hung_worker_dll SHARED tests/hung_worker_dll.cpp)
  set_target_properties(hung_worker_dll PROPERTIES
    OUTPUT_NAME "worker"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")

  add_library(titan_runtime_core_dev STATIC ${RUNTIME_MENU_SOURCES} ${RUNTIME_IMGUI_SOURCES})
  target_include_directories(titan_runtime_core_dev PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps
    ${CMAKE_CURRENT_SOURCE_DIR}/host
    ${YTXW_DIR}/include
    ${YTXW_DIR}/src)
  target_compile_definitions(titan_runtime_core_dev PUBLIC CLIENT_DEV_LOCAL=1)
  target_link_libraries(titan_runtime_core_dev PUBLIC
    ytxw_core_dev d3d11 dxgi dcomp dwmapi dwrite ole32 winmm advapi32 user32 gdi32)
  target_compile_options(titan_runtime_core_dev PRIVATE /W0)

  add_library(titan-dev-dll SHARED runtime/entry.cpp)
  target_include_directories(titan-dev-dll PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps
    ${CMAKE_CURRENT_SOURCE_DIR}/host
    ${YTXW_DIR}/include
    ${YTXW_DIR}/src)
  target_compile_definitions(titan-dev-dll PRIVATE CLIENT_DEV_LOCAL=1)
  target_link_libraries(titan-dev-dll PRIVATE titan_runtime_core_dev)
  target_compile_options(titan-dev-dll PRIVATE /W0)
  set_target_properties(titan-dev-dll PROPERTIES
    OUTPUT_NAME "titandev"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin")
  add_custom_command(TARGET titan-dev-dll POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "$<TARGET_FILE:titan-dev-dll>"
      "${CMAKE_BINARY_DIR}/bin/titan-dev.dll")

  add_executable(titan-dev-exe WIN32 runtime/dev_main.cpp runtime/entry.cpp)
  target_include_directories(titan-dev-exe PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime/core/deps
    ${CMAKE_CURRENT_SOURCE_DIR}/host
    ${YTXW_DIR}/include
    ${YTXW_DIR}/src)
  target_compile_definitions(titan-dev-exe PRIVATE CLIENT_DEV_LOCAL=1)
  target_link_libraries(titan-dev-exe PRIVATE titan_runtime_core_dev)
  target_compile_options(titan-dev-exe PRIVATE /W0)
  set_target_properties(titan-dev-exe PROPERTIES
    OUTPUT_NAME "titandev-exe"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin")
  add_custom_command(TARGET titan-dev-exe POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "$<TARGET_FILE:titan-dev-exe>"
      "${CMAKE_BINARY_DIR}/bin/titan-dev.exe")
endif()
