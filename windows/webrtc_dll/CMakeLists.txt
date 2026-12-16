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

# dummy.cpp は日本語コメントを含む UTF-8 ソースなので、コードページに
# 依存せずコンパイルできるよう MSVC では /utf-8 を指定する。
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  target_compile_options(webrtc PRIVATE /utf-8)
endif()

# C API のシンボル一覧から .def を生成する。
#
# libwebrtc-c.lib には bcryptprimitives.dll などの import library も
# アーカイブメンバーとして含まれる。WHOLEARCHIVE を使うと lld-link が
# import library を通常のオブジェクトとして扱い、.idata$4 のエラーになる。
# そのため .def で C API のシンボルだけをエクスポートし、リンカに
# 必要なオブジェクトを引かせる。シンボル一覧はコンパイラのツールセットに
# 合わせて取得する。Visual Studio の C++ ツールセットだけでビルドできるよう、
# MSVC では dumpbin 相当の link.exe /dump /symbols を使う。
if(WIN32)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    get_filename_component(CLANG_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(LLVM_NM "${CLANG_BIN_DIR}/llvm-nm.exe")
    if(NOT EXISTS "${LLVM_NM}")
      find_program(LLVM_NM llvm-nm)
    endif()
    if(NOT LLVM_NM)
      message(FATAL_ERROR "llvm-nm not found; it is required to generate webrtc_c_api.def")
    endif()

    execute_process(
      COMMAND "${LLVM_NM}" --defined-only --extern-only "${LIBWEBRTC_C_LIB}"
      OUTPUT_VARIABLE WEBRTC_SYMBOL_OUTPUT
      ERROR_VARIABLE WEBRTC_SYMBOL_ERROR
      RESULT_VARIABLE WEBRTC_SYMBOL_RESULT
    )
    if(NOT WEBRTC_SYMBOL_RESULT EQUAL 0)
      message(FATAL_ERROR "llvm-nm failed: ${WEBRTC_SYMBOL_ERROR}")
    endif()

    string(REPLACE "\r\n" "\n" WEBRTC_SYMBOL_OUTPUT "${WEBRTC_SYMBOL_OUTPUT}")
    string(REPLACE "\n" ";" WEBRTC_SYMBOL_LINES "${WEBRTC_SYMBOL_OUTPUT}")
    set(WEBRTC_DEF_LINES "EXPORTS")
    foreach(line IN LISTS WEBRTC_SYMBOL_LINES)
      if(line MATCHES "^[0-9A-Fa-f]+[ \t]+([A-Za-z])[ \t]+((webrtc_|std_string_|libyuv_)[A-Za-z0-9_]+)$")
        set(sym_type "${CMAKE_MATCH_1}")
        set(sym_name "${CMAKE_MATCH_2}")
        if(sym_type MATCHES "^[TtWw]$")
          list(APPEND WEBRTC_DEF_LINES "  ${sym_name}")
        elseif(sym_type MATCHES "^[RDBC]$")
          list(APPEND WEBRTC_DEF_LINES "  ${sym_name} DATA")
        endif()
      endif()
    endforeach()
  elseif(MSVC)
    # link.exe の /dump /symbols で COFF シンボルテーブルを取得する。
    # 出力形式は dumpbin /symbols と同じで、定義済みの外部シンボルは
    # `SECTn ... External | <name>`、未定義は `UNDEF ... External | <name>`
    # になる。関数は型の列に `()` が付き、データには付かない。
    if(NOT CMAKE_LINKER)
      message(FATAL_ERROR "link.exe not found; it is required to generate webrtc_c_api.def")
    endif()
    # /symbols の出力は巨大なので一度ファイルへ書き、必要な行だけを読む。
    set(WEBRTC_SYMBOL_FILE "${CMAKE_CURRENT_BINARY_DIR}/webrtc_c_api_symbols.txt")
    execute_process(
      COMMAND "${CMAKE_LINKER}" /dump /symbols "${LIBWEBRTC_C_LIB}"
      OUTPUT_FILE "${WEBRTC_SYMBOL_FILE}"
      ERROR_VARIABLE WEBRTC_SYMBOL_ERROR
      RESULT_VARIABLE WEBRTC_SYMBOL_RESULT
    )
    if(NOT WEBRTC_SYMBOL_RESULT EQUAL 0)
      message(FATAL_ERROR "link.exe /dump /symbols failed: ${WEBRTC_SYMBOL_ERROR}")
    endif()

    file(STRINGS "${WEBRTC_SYMBOL_FILE}" WEBRTC_SYMBOL_LINES
      REGEX "^[0-9A-Fa-f]+[ ]+[0-9A-Fa-f]+[ ]+SECT[0-9A-Fa-f]+[ ]+.*External[ ]+\\|[ ]*(webrtc_|std_string_|libyuv_)[A-Za-z0-9_]+[ ]*$")
    file(REMOVE "${WEBRTC_SYMBOL_FILE}")

    set(WEBRTC_DEF_LINES "EXPORTS")
    foreach(line IN LISTS WEBRTC_SYMBOL_LINES)
      if(line MATCHES "\\|[ ]*((webrtc_|std_string_|libyuv_)[A-Za-z0-9_]+)[ ]*$")
        set(sym_name "${CMAKE_MATCH_1}")
        if(line MATCHES "\\(\\)")
          list(APPEND WEBRTC_DEF_LINES "  ${sym_name}")
        else()
          list(APPEND WEBRTC_DEF_LINES "  ${sym_name} DATA")
        endif()
      endif()
    endforeach()
  else()
    message(FATAL_ERROR "Unsupported compiler for webrtc.dll: ${CMAKE_CXX_COMPILER_ID}")
  endif()

  list(REMOVE_DUPLICATES WEBRTC_DEF_LINES)
  list(LENGTH WEBRTC_DEF_LINES WEBRTC_DEF_LINE_COUNT)
  if(WEBRTC_DEF_LINE_COUNT LESS_EQUAL 1)
    message(FATAL_ERROR "Failed to extract C API symbols from ${LIBWEBRTC_C_LIB}")
  endif()
  string(REPLACE ";" "\n" WEBRTC_DEF_CONTENT "${WEBRTC_DEF_LINES}")
  set(WEBRTC_C_API_DEF "${CMAKE_CURRENT_BINARY_DIR}/webrtc_c_api.def")
  file(WRITE "${WEBRTC_C_API_DEF}" "${WEBRTC_DEF_CONTENT}\n")

  target_link_options(webrtc PRIVATE "/DEF:${WEBRTC_C_API_DEF}")
endif()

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
