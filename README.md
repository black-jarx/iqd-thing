# IQD Currency Distributor (Native C++20 + Slint UI + CMake + Ninja)

A native desktop rewrite of the Iraqi Dinar currency distributor built with C++20, Slint UI, CMake, and Ninja.

## Features
- **3 Smart Distribution Modes**: Balanced (`متوازن ذكي`), Fewest Notes (`أقل أوراق`), and Small Change (`فكة / صغيرة`).
- **Manual Denomination Locking**: Lock or adjust any denomination count (`+` / `−` / direct entry) and automatically redistribute the remaining balance across unlocked notes.
- **Bundle Counting**: Displays full bundles (`ربطة` = 100 notes) plus loose notes for every denomination.
- **Arabic-Indic Digit Support**: Accepts both `0-9` and `٠-٩` / `۰-۹` input with live comma formatting.
- **Arabic Words (Tafqeet)**: Live readout of the total amount written in Arabic words.
- **Smart Rounding**: One-click round down / round up when an amount isn't divisible by 250 IQD.
- **Native Windows Clipboard**: Copies a formatted Arabic summary (UTF-16 via Win32 clipboard API).
- **Light & Dark Themes**: Toggle directly from the header bar.
- **Value Breakdown Bar**: Stacked proportional bar showing each denomination's share.

## Build Locally (Windows 64-bit with CMake + Ninja)
Prerequisites:
- CMake 3.21+
- Ninja (`winget install Ninja-build.Ninja`)
- Visual Studio 2022 (Desktop development with C++, x64 Native Tools Command Prompt)
- Rust toolchain (`rustup`), OR a pre-built Slint C++ SDK extracted and passed via `-DCMAKE_PREFIX_PATH`

```powershell
# Using CMakePresets.json:
cmake --preset win64-ninja-release
cmake --build --preset win64-ninja-release
.\build\iqd_currency_distributor.exe
```

Or manually:
```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
.\build\iqd_currency_distributor.exe
```

## GitHub Actions CI
Push this repository to GitHub and `.github/workflows/build-windows.yml` automatically sets up MSVC x64, Ninja, CMake, and Rust, builds the Release binary, packages the `.exe` + Slint runtime DLLs into `iqd_currency_distributor-win64.zip`, and uploads it as a workflow artifact (and attaches it to GitHub Releases on `v*` tags).
