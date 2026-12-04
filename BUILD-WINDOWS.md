# Building and Running `gufo-windows` on AMD Strix Halo (Windows 11)

This repository is a native **Windows 11 (`x64`) port** of [`mikealanni/gufo`](https://github.com/mikealanni/gufo) (itself a fork of [`gufo-org/gufo`](https://github.com/gufo-org/gufo), MIT license) enabling **cooperative AMD Radeon 8060S (`gfx1151`) GPU + Ryzen AI XDNA2 NPU prefill offload**, **embedded MTP / DFlash2 speculative decoding**, and the standalone NPU tools (`gufo-gen.exe`, `gufo-npu.exe`) on Windows without WSL2.

## Verified Hardware & Measured Performance

Tested live on **AMD Ryzen AI MAX+ 395** (Radeon 8060S `gfx1151` + XDNA2 NPU, 64 GB unified LPDDR5X, Windows 11, AMD NPU driver + XRT 2.21):

| Test (`Qwen3.6-35B-A3B-MTP-UD-Q4_K_XL.gguf`, 21.28 GiB) | GPU only | GPU + XDNA2 NPU (`GUFO_NPU_DIR=tools\npu`) |
| --- | ---: | ---: |
| `gufo.exe bench -p 4096` (prefill) | 2,839.98 tok/s | **3,001.06 tok/s** (+5.7%, identical output SHA-256) |
| `gufo.exe bench -p 8192` (prefill) | — | **2,910.76 tok/s** |
| `gufo.exe bench -n 64` (plain decode) | 61.75–62.26 tok/s | 61.88 tok/s |
| `gufo.exe serve llm` + `--speculative mtp --mtp-model embedded` (reasoning prose) | — | **93.8 tok/s** (72.9% draft acceptance) |
| `gufo.exe serve llm` + `--speculative mtp --mtp-model embedded --think off` (Python code) | — | **100.9 tok/s** (9.99 ms/tok mean ITL) |

| Test (`Inkling-2-Mini-Uncensored-AD-Q5_K.gguf`, 17.84 GiB, `Q5_1`/`Q5_K` load repack) | GPU only | GPU + XDNA2 NPU (`INKLING_NPU=1`) |
| --- | ---: | ---: |
| `gufo.exe serve llm` (`7.3K` prompt prefill, plain decode) | **1,732.1 tok/s** (25.4 tok/s tg) | 1,596.1 tok/s (25.5 tok/s tg, 1,332 NPU layers @ 3.13 ms/layer) |
| `gufo.exe serve llm` (`11.4K` prompt prefill, plain decode) | **1,657.6 tok/s** (25.1 tok/s tg) | 1,566.2 tok/s (24.7 tok/s tg) |

*(For 140–159 tok/s on code/JSON, add a compatible DFlash2 draft GGUF with `--speculative dflash2 --dflash-model <path>` or `--speculative auto --dflash-model <path> --mtp-model embedded`.)*

---

## Prerequisites

1. **Visual Studio 2022** (or Build Tools 2022) with the **Desktop development with C++** workload (MSVC `14.44+` x64 tools + Ninja).
2. **CMake >= 4.0** (required for Clang 24 `clang-cl` HIP ABI detection on Windows; CMake 3.31 fails `Windows-MSVC.cmake` compiler version detection during `enable_language(HIP)`).
   - If you use vcpkg, vcpkg automatically downloads CMake 4.x under `%VCPKG_ROOT%\downloads\tools\cmake-4.*\...\bin\cmake.exe`.
3. **AMD TheRock HIP SDK for `gfx1151` (Windows)** (tested with **TheRock 10.1.0** `therock-dist-windows-gfx1151-10.1.0.tar.gz`, e.g. extracted to `D:\sdk\therock`):
   - Patch the Clang 24 `<cmath>` forward declarations for MSVC 14.44 compatibility:
     ```powershell
     python tools\windows\patch_sdk_math.py D:\sdk\therock
     ```
4. **AMD Ryzen AI NPU Driver + XRT 2.21 Windows SDK**:
   - Ensure the AMD IPU / NPU driver is installed so `C:\Windows\System32\xrt_coreutil.dll` is present.
   - Extract the matching **XRT Windows SDK** (`xrt_windows_sdk.zip`, headers + `xrt_coreutil.lib`), e.g. to `D:\sdk\xrt\xrt_sdk\xrt`.
5. **vcpkg (`x64-windows`)** (e.g. `D:\sdk\vcpkg`):
   ```powershell
   D:\sdk\vcpkg\vcpkg.exe install curl icu libjpeg-turbo libpng libwebp openssl zlib --triplet x64-windows
   ```

---

## Build Instructions

Open **Command Prompt (`cmd.exe`)** and configure + build with the `windows-npu-release` preset.

> **Important:** `vcvars64.bat` overrides `VCPKG_ROOT` with Visual Studio's empty bundled `VC\vcpkg` directory, so always set `VCPKG_ROOT` **after** calling `vcvars64.bat`.

```cmd
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
set "HIP_PATH=D:\sdk\therock"
set "VCPKG_ROOT=D:\sdk\vcpkg"

cmake --preset windows-npu-release ^
  -DGUFO_XRT_INCLUDE_DIR=D:/sdk/xrt/xrt_sdk/xrt/include ^
  -DGUFO_XRT_LIB_DIR=D:/sdk/xrt/xrt_sdk/xrt/lib

cmake --build --preset windows-npu-release --parallel 8
```

*(If `cmake` on `PATH` is older than 4.0, invoke CMake 4.x directly, e.g. `D:\sdk\vcpkg\downloads\tools\cmake-4.4.5-windows\cmake-4.4.5-windows-x86_64\bin\cmake.exe`.)*

### Build Outputs

All executables and required runtime DLLs (TheRock HIP/rocBLAS/hipBLASLt DLLs + `rocblas/` + `hipblaslt/` kernel databases + vcpkg DLLs) are automatically staged to:

- `build\windows-npu-release\gufo.exe` — main LLM inference server, benchmark, chat, prompt, and diagnostics CLI
- `build\windows-npu-release\gufo-gen.exe` — standalone pure-NPU generation engine
- `build\windows-npu-release\gufo-npu.exe` — standalone NPU LFM3 tool

### Build Scope

By default on Windows, the `windows-npu-release` preset sets:
- `ENGINE_ENABLE_HIP=ON` (AMD `gfx1151` GPU kernels)
- `GUFO_ENABLE_NPU=ON` (XRT 2.21 XDNA2 NPU cooperative prefill offload)
- `GUFO_BUILD_NPU_ENGINE=ON` (`gufo-gen.exe` and `gufo-npu.exe`)
- `GUFO_ENABLE_MEDIA=OFF` (focused LLM + NPU build; excludes video/TTS/ASR/image backends)

---

## Running `gufo.exe` on Windows

### Diagnostics

```powershell
.\build\windows-npu-release\gufo.exe diagnose
```

### Benchmark with GPU + XDNA2 NPU Prefill + Embedded MTP

```powershell
$env:GUFO_NPU_DIR = "$PWD\tools\npu"
$env:GUFO_NPU_STATS = "1"   # optional: print per-layer NPU timing breakdown

.\build\windows-npu-release\gufo.exe bench `
  -m path\to\Qwen3.6-35B-A3B-MTP-UD-Q4_K_XL.gguf `
  -p 4096,8192 -n 128 -r 1 `
  --speculative mtp --mtp-model embedded -v
```

### Start OpenAI-Compatible HTTP Server (`gufo serve llm`)

```powershell
$env:GUFO_NPU_DIR = "$PWD\tools\npu"

.\build\windows-npu-release\gufo.exe serve llm `
  -m path\to\Qwen3.6-35B-A3B-MTP-UD-Q4_K_XL.gguf `
  --speculative mtp --mtp-model embedded `
  --host 127.0.0.1 --port 8080
```

With a DFlash2 companion draft GGUF for maximum code/JSON speed (auto-switching between DFlash2 and embedded MTP):

```powershell
$env:GUFO_NPU_DIR = "$PWD\tools\npu"

.\build\windows-npu-release\gufo.exe serve llm `
  -m path\to\Qwen3.6-35B-A3B-MTP-UD-Q4_K_XL.gguf `
  --speculative auto `
  --dflash-model path\to\dflash2.gguf `
  --mtp-model embedded `
  --host 127.0.0.1 --port 8080
```

---

## Key Windows Porting Notes

- **TheRock HIP include priority:** The Windows XRT SDK bundles legacy `include/hip/` headers that conflict with ROCm 10.1 / Clang 24. `CMakeLists.txt` inserts `${ROCM_PATH}/include` with `BEFORE SYSTEM` so TheRock's HIP headers always resolve first.
- **`/Zc:__cplusplus`:** Enabled globally on Windows so XRT C++ headers select `std::any` instead of requiring Boost.
- **Clang 24 HIP device optimization & parallel builds:** Mirrors upstream's Windows HIP flag rewrites (`/Ob1` -> `/Ob2`, `/O2` -> `/O2 /clang:-O3`, `/Fo<OBJECT>` -> `-o <OBJECT>`).
- **Zero-copy XRT userptr BOs with automatic fallback:** Windows XRT 2.21 supports userptr BOs natively on Strix Halo; `npu_gemm.cpp` also falls back gracefully to private host-only BOs if a driver/buffer rejects userptr registration.
- **POSIX compatibility layer (`src/core/platform/win32_compat.hpp`, `win32_sockets.hpp`):** Maps `mmap`/`pread`/`pwrite`/`flock`/virtual `dirfd` (`openat`/`fstatat`/`unlinkat`/`renameat`/`RENAME_NOREPLACE`) and Winsock2 non-blocking/poll sockets to native Win32 APIs while keeping all Linux code paths untouched under `#if !defined(_WIN32)`.
