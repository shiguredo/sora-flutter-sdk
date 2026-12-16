cmake_minimum_required(VERSION 3.18)
project(sora_sdk LANGUAGES C CXX)

set(PLUGIN_NAME "sora_sdk_plugin")

# ネイティブ依存 (0032) のインストール先パス
# CMAKE_CURRENT_SOURCE_DIR は add_subdirectory 経由でビルドすると
# .plugin_symlinks 以下の symlink パスを指す場合があるため、
# REALPATH で実際のパスを解決してから相対パスを計算する。
get_filename_component(SORA_SDK_ROOT "${CMAKE_CURRENT_LIST_DIR}" REALPATH)
set(LIBWEBRTC_C_DIR "${SORA_SDK_ROOT}/../third_party/libwebrtc-c")
set(LIBWEBRTC_C_BUILD_DIR "${LIBWEBRTC_C_DIR}/build-windows_x86_64")
set(WEBRTC_INCLUDE_DIR "${LIBWEBRTC_C_BUILD_DIR}/_deps/webrtc/include")
set(LIBWEBRTC_C_LIB "${LIBWEBRTC_C_BUILD_DIR}/libwebrtc-c.lib")
set(WEBRTC_LIB "${LIBWEBRTC_C_BUILD_DIR}/_deps/webrtc/lib/webrtc.lib")
set(WEBRTC_DLL_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/webrtc_dll")
set(WEBRTC_DLL_IMPORT_LIB "${WEBRTC_DLL_BUILD_DIR}/$<CONFIG>/webrtc_dll.lib")
set(WEBRTC_DLL "${WEBRTC_DLL_BUILD_DIR}/$<CONFIG>/webrtc.dll")

# libwebrtc-c を clang-cl + libc++ の webrtc.dll に分離する。
# libwebrtc-c.lib / webrtc.lib は clang-cl + libc++ でビルド済みだが、
# DLL 側でコンパイルするのは STL を使わないダミーだけなので MSVC ツールセットでよい。
# 親プロジェクトの generator に合わせて、別の CMake プロジェクトとしてビルドする。
if(CMAKE_GENERATOR MATCHES "Visual Studio")
  set(WEBRTC_DLL_GENERATOR_ARGS -G "${CMAKE_GENERATOR}")
  if(CMAKE_GENERATOR_PLATFORM)
    list(APPEND WEBRTC_DLL_GENERATOR_ARGS -A "${CMAKE_GENERATOR_PLATFORM}")
  else()
    list(APPEND WEBRTC_DLL_GENERATOR_ARGS -A x64)
  endif()
else()
  set(WEBRTC_DLL_GENERATOR_ARGS
    -G "${CMAKE_GENERATOR}"
    "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
    "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
    "-DCMAKE_BUILD_TYPE=$<CONFIG>"
  )
endif()

# === sora_sdk_plugin.dll (MethodChannel + sora_* ブリッジ) ===
# libwebrtc-c の C API は Windows だけ webrtc.dll に分離する。
# プラグインは MethodChannel と sora_* ブリッジを持ち、C API は import lib 経由で呼ぶ。

add_library(${PLUGIN_NAME} SHARED
  "push_audio_device.cpp"
  "include/sora_sdk/sora_sdk_plugin_c_api.h"
  "sora_sdk_plugin_c_api.cpp"
  "sora_sdk_plugin.cpp"
  "sora_sdk_plugin.h"
  "sora_audio_devices.cpp"
  "sora_audio_devices.h"
  "sora_camera_capturer.cpp"
  "sora_camera_capturer.h"
  "windows_rendering_sink.h"
  "windows_rendering_sink.cpp"
  "windows_bridge.c"
)

add_custom_target(webrtc_dll_target
  COMMAND "${CMAKE_COMMAND}"
    -S "${CMAKE_CURRENT_SOURCE_DIR}/webrtc_dll"
    -B "${WEBRTC_DLL_BUILD_DIR}"
    ${WEBRTC_DLL_GENERATOR_ARGS}
    "-DLIBWEBRTC_C_LIB=${LIBWEBRTC_C_LIB}"
    "-DWEBRTC_LIB=${WEBRTC_LIB}"
  COMMAND "${CMAKE_COMMAND}"
    --build "${WEBRTC_DLL_BUILD_DIR}"
    --config "$<CONFIG>"
  VERBATIM
)
add_dependencies(${PLUGIN_NAME} webrtc_dll_target)

apply_standard_settings(${PLUGIN_NAME})
set_target_properties(${PLUGIN_NAME} PROPERTIES CXX_VISIBILITY_PRESET hidden)
set_target_properties(${PLUGIN_NAME} PROPERTIES
  MSVC_RUNTIME_LIBRARY "MultiThreaded")
# ソースファイルが UTF-8 で保存されている場合、MSVC の Shift-JIS コードページで
# C4819 警告 → /WX でエラーになる問題を回避する。
target_compile_options(${PLUGIN_NAME} PRIVATE "/utf-8")
# libwebrtc-c のヘッダは不完全型を仮引数リストで使用しているため C4115 が発生する。
# サードパーティヘッダのため警告を抑制する。
target_compile_options(${PLUGIN_NAME} PRIVATE "/wd4115")
# Release ビルドでも PDB を生成してデバッグ可能にする
target_compile_options(${PLUGIN_NAME} PRIVATE "$<$<CONFIG:Release>:/Zi>")
target_link_options(${PLUGIN_NAME} PRIVATE "$<$<CONFIG:Release>:/DEBUG:FULL>")
target_compile_definitions(${PLUGIN_NAME} PRIVATE FLUTTER_PLUGIN_IMPL)
# webrtc.dll から C API を import するため、ヘッダの WEBRTC_EXPORT を
# __declspec(dllimport) に上書きする。共通ヘッダ側は #ifndef ガード付き。
target_compile_definitions(${PLUGIN_NAME} PRIVATE
  "WEBRTC_EXPORT=__declspec(dllimport)")
target_include_directories(${PLUGIN_NAME} INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(${PLUGIN_NAME} PRIVATE
  "${LIBWEBRTC_C_DIR}/include"
  "${WEBRTC_INCLUDE_DIR}"
)
# libwebrtc-c の静的ライブラリは webrtc.dll にリンクし、
# プラグインはその import lib だけをリンクする。
target_link_libraries(${PLUGIN_NAME} PRIVATE
  flutter
  flutter_wrapper_plugin
  "${WEBRTC_DLL_IMPORT_LIB}"
  mfplat.lib
  mf.lib
  mfreadwrite.lib
  mfuuid.lib
  secur32.lib
  winmm.lib
  dmoguids.lib
  msdmo.lib
  strmiids.lib
  ole32.lib
  oleaut32.lib
  propsys.lib
  iphlpapi.lib
  d3d11.lib
  dxgi.lib
  dwmapi.lib
  shcore.lib
  wmcodecdspuuid.lib
)

# ビルド時にネイティブ依存を自動取得する
find_program(DART_EXECUTABLE dart)
if(DART_EXECUTABLE)
  add_custom_target(fetch_native_deps_windows
    COMMAND "${DART_EXECUTABLE}" run
      "${SORA_SDK_ROOT}/../scripts/fetch_native_deps.dart"
      windows_x86_64
    WORKING_DIRECTORY "${SORA_SDK_ROOT}/.."
  )
  add_dependencies(${PLUGIN_NAME} fetch_native_deps_windows)
  add_dependencies(webrtc_dll_target fetch_native_deps_windows)
endif()

# 他プラットフォームと同様に dart:ffi コードはプラグイン DLL に統合済みのため、
# webrtc.dll だけをアプリのバンドルへコピーする。
set(sora_sdk_bundled_libraries
  "${WEBRTC_DLL}"
  PARENT_SCOPE
)
