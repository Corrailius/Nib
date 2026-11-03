# Recludium-YDAYS
![please check you're connect en retry to view our logo](assets/image.png)




# recludium: tiny terminal text editor (skeleton)

Keys: arrows / Home / End / PgUp / PgDn, Backspace, Delete, Enter, Tab,
Ctrl-S save, Ctrl-Q quit (press twice if unsaved).

## 1. Install the tools

### Linux
- Debian/Ubuntu/Mint: `sudo apt update && sudo apt install build-essential cmake git`
- Fedora:             `sudo dnf install gcc-c++ cmake make git`
- Arch:               `sudo pacman -S base-devel cmake git`

### Windows: option A (recommended): GCC via MSYS2
1. Install MSYS2 from https://www.msys2.org
2. Open the "MSYS2 UCRT64" terminal and run:
   `pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja git`
3. (Optional) add `C:\msys64\ucrt64\bin` to your Windows PATH to build from PowerShell.

### Windows: option B: MSVC
Install "Build Tools for Visual Studio" and select "Desktop development with C++"
(includes CMake). Build from the "Developer PowerShell for VS".

## 2. Build
    cmake -S . -B build -G Ninja      # on Linux you can drop -G Ninja
    cmake --build build
    ./build/ted notes.txt             # Windows: build\ted.exe notes.txt

Debug build: add `-DCMAKE_BUILD_TYPE=Debug` to the first command.

## 3. Layout
    src/platform.h        the only OS-facing interface
    src/platform_posix.cpp  Linux (and macOS later)
    src/platform_win.cpp    Windows console
    src/keys.h            key codes shared by everything
    src/buffer.*          gap buffer
    src/main.cpp          editor state, rendering, input handling

## 4. Known TODOs (good tasks for teammates later)
- Line index cache (rendering is O(file size) per frame)
- Wide-character (CJK/emoji) display width
- Safe save (temp file + atomic rename)
- Undo/redo, search, line numbers, config file, tests for buffer.cpp

-

this project is a branching Repo from the recludium project directed towards YDAYS
