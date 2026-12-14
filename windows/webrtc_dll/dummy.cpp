// webrtc.dll のリンク対象を作るためのダミー。
// C API の実体は libwebrtc-c.lib から取り込む。
extern "C" __declspec(dllexport) void webrtc_dll_dummy() {}
