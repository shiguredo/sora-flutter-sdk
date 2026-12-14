cmake_minimum_required(VERSION 3.18)
project(webrtc_dll LANGUAGES C CXX)

# 親の windows/CMakeLists.txt から -D で渡される。
if(NOT LIBWEBRTC_C_LIB)
  message(FATAL_ERROR "LIBWEBRTC_C_LIB is required")
endif()
if(NOT WEBRTC_LIB)
  message(FATAL_ERROR "WEBRTC_LIB is required")
endif()

# アプリ側の Debug / Profile / Release に合わせる。
if(GENERATOR_IS_MULTI_CONFIG)
  set(CMAKE_CONFIGURATION_TYPES "Debug;Profile;Release" CACHE STRING "" FORCE)
endif()
set(CMAKE_C_FLAGS_PROFILE "${CMAKE_C_FLAGS_RELEASE}")
set(CMAKE_CXX_FLAGS_PROFILE "${CMAKE_CXX_FLAGS_RELEASE}")
set(CMAKE_SHARED_LINKER_FLAGS_PROFILE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE}")

# libwebrtc-c / webrtc.lib は /MT でビルドされているため、DLL も /MT に揃える。
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

# C API の実体は libwebrtc-c.lib から取り込む。ダミーの C++ ソースで
# C++ リンカーを起動し、C++ のランタイムもリンクできるようにする。
add_library(webrtc SHARED dummy.cpp)

target_link_libraries(webrtc PRIVATE
  "${LIBWEBRTC_C_LIB}"
  "${WEBRTC_LIB}"
  ntdll.lib
  synchronization.lib
  userenv.lib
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

# C API のシンボルを DLL のエクスポートテーブルへ含める。
target_link_options(webrtc PRIVATE "/WHOLEARCHIVE:${LIBWEBRTC_C_LIB}")

# libc++ のオブジェクトと MSVC STL の既定ライブラリが同時にリンクされると
# std::terminate などが重複するため、MSVC STL の既定ライブラリを外す。
# CRT (libcmt / vcruntime / ucrt) は /MT の既定のまま使う。
target_link_options(webrtc PRIVATE
  "/NODEFAULTLIB:msvcprt.lib"
  "/NODEFAULTLIB:libcpmt.lib"
)

# import lib は既存の webrtc.lib と衝突しないよう webrtc_dll.lib にする。
set_target_properties(webrtc PROPERTIES
  OUTPUT_NAME webrtc
  ARCHIVE_OUTPUT_NAME webrtc_dll
  PREFIX ""
)
