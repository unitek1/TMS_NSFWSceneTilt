# Build

This branch builds one SE/AE/VR DLL with CommonLibSSE-NG. There is no separate VR enable switch or SE/AE-only archive path.

## Requirements

- Windows x64, a C++23-capable MSVC toolchain, CMake 3.24+ and Ninja.
- CommonLibSSE-NG 12.1.0 source ([8ffc2b74](https://github.com/alandtse/CommonLibSSE-NG/tree/8ffc2b74af015f837de53cc02b0cb470a15678e4)), including its OpenVR submodule.
- ABI-compatible dependencies required by CommonLib, including spdlog, fmt, DirectXTK, DirectXMath and rapidcsv. This project uses the dynamic Release CRT (`/MD`, iterator level 0).

Set `COMMONLIBSSE_SOURCE_DIR` to the CommonLib checkout and provide dependency locations using `CMAKE_PREFIX_PATH` or your CMake toolchain. For example, from a Visual Studio x64 developer shell:

```powershell
$env:COMMONLIBSSE_SOURCE_DIR = "C:/src/CommonLibSSE-NG"
$env:CMAKE_PREFIX_PATH = "C:/deps/x64-windows-static-md"
cmake --preset release
cmake --build --preset release
```

Output: `build/release/TMS_NSFWSceneTilt.dll`.
The source path can also be passed as `-DCOMMONLIBSSE_SOURCE_DIR=...`.
SE, AE and VR support are always enabled; CommonLib is built from source with the plugin.
The `debug` preset retains the Release CRT/STL ABI required by the plugin's PCH.

The local test build used MSVC 19.50, CommonLib 12.1.0 and Release `/O2 /Ob2`, with IPO disabled.
These build changes permit VR loading; terrain, pose and restoration logic remain the upstream implementation and require in-game validation.
Dependency source/license information is retained in `sdk/DEPENDENCIES.json` and `THIRD_PARTY_NOTICES.md`.
