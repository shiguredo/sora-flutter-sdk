// swift-tools-version: 5.9

import Foundation
import PackageDescription

let packageRoot = URL(fileURLWithPath: #filePath).deletingLastPathComponent().path
let exportedSymbolsPath = "\(packageRoot)/exported_symbols.exp"
// Dart FFI が実行時に dlsym で解決する libwebrtc_c の C API シンボル一覧。
// libwebrtc_c 0.160.0 の XCFramework は同一アーカイブ内に同名オブジェクトが
// 重複して収録されているため、-all_load を使うと重複シンボルでリンクできない。
// 代わりにこれらを -u で明示的にリンク対象へ残す。
let ffiSymbolsPath = "\(packageRoot)/ffi_symbols.txt"
let ffiSymbolsText = try! String(contentsOfFile: ffiSymbolsPath, encoding: .utf8)
let ffiSymbolLinkerFlags =
  ffiSymbolsText
  .split(whereSeparator: { $0.isNewline })
  .filter { !$0.isEmpty && !$0.hasPrefix("#") }
  .map { "-Wl,-u,_\($0)" }
let libwebrtcCXCFrameworkURL =
  "https://github.com/shiguredo/webrtc-rs/releases/download/0.160.0/libwebrtc_c.xcframework.zip"
let libwebrtcCXCFrameworkChecksum =
  "e9813793399d1a2bba2d245c04f5ab70c25b9c25b8bf824a073eafa9f41986be"

let package = Package(
  name: "sora_sdk",
  platforms: [
    .macOS("15.0")
  ],
  products: [
    .library(name: "sora-sdk", targets: ["sora_sdk"])
  ],
  dependencies: [
    .package(name: "FlutterFramework", path: "../FlutterFramework")
  ],
  targets: [
    .binaryTarget(
      name: "webrtc_c",
      url: libwebrtcCXCFrameworkURL,
      checksum: libwebrtcCXCFrameworkChecksum
    ),
    .target(
      name: "CWebrtc",
      dependencies: [
        "webrtc_c"
      ],
      path: "Sources/CWebrtc",
      publicHeadersPath: "CWebrtc",
      cSettings: [
        .define("WEBRTC_MAC", to: "1"),
        .define("WEBRTC_POSIX", to: "1"),
        .define("OPENSSL_IS_BORINGSSL", to: "1"),
        .define("NDEBUG"),
      ]
    ),
    .target(
      name: "sora_sdk",
      dependencies: [
        "CWebrtc",
        .product(name: "FlutterFramework", package: "FlutterFramework"),
      ],
      path: "Sources/sora_sdk",
      linkerSettings: [
        .linkedLibrary("c++"),
        .linkedLibrary("c++abi"),
        .linkedFramework("AVFoundation"),
        .linkedFramework("AudioToolbox"),
        .linkedFramework("CoreAudio"),
        .linkedFramework("CoreServices"),
        .linkedFramework("CoreMedia"),
        .linkedFramework("CoreVideo"),
        .linkedFramework("IOSurface"),
        .linkedFramework("Metal"),
        .linkedFramework("MetalKit"),
        .linkedFramework("Network"),
        .linkedFramework("QuartzCore"),
        .linkedFramework("ScreenCaptureKit"),
        .linkedFramework("Security"),
        .linkedFramework("VideoToolbox"),
        .unsafeFlags(["-ObjC"] + ffiSymbolLinkerFlags),
        .unsafeFlags(
          [
            "-Xlinker", "-exported_symbols_list",
            "-Xlinker", exportedSymbolsPath,
          ], .when(configuration: .release)),
      ]
    ),
  ]
)
