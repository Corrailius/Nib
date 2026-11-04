# Recludium — Technical Documentation

*Version 0.1 · Minimalist terminal text editor · C++17 · Linux and Windows (macOS planned)*

## Introduction

`Recludium` is a text editor that runs in a **terminal**: a text-based window where users enter commands and interact with programs using the keyboard, rather than through graphical windows and a mouse. It takes inspiration from **nano**, a widely used, beginner-friendly terminal editor, but is written from scratch in **C++17** (the 2017 version of the C++ programming language). Its primary goal is to use as few system resources as possible: processor time, memory and disk space.

In version 0.1, `Recludium` can open, edit and save text files on Linux and Windows. The project is being developed by a team of four. This document is intended for both people joining the project and readers who are not developers. It explains how to build the project ([§2](#2-building-the-project)), how its files are organised ([§3](#3-project-architecture)), how its main components work ([§4](#4-the-platform-layer-platformh)–[§10](#10-keyboard-shortcuts)), which coding conventions to follow ([§11](#11-coding-conventions)), what remains to be done ([§12](#12-known-limitations-and-future-improvements)), and how to contribute ([§13](#13-contribution-guide)). Technical terms are explained when they first appear. References and acknowledgements are listed at the end ([§14](#14-references) and [§15](#15-acknowledgements)).

## 1. Objectives

`Recludium` is a terminal-based text editor inspired by nano. Its main objective is to use as few system resources as possible:

- **CPU: 0% while idle.** The editor blocks while waiting for a key press. It does not use a timer, an active waiting loop (a loop that continuously checks for events), or periodic screen redraws.
- **RAM: a few hundred KB** for small files. The text buffer starts with 1 KB of allocated space and doubles in capacity when necessary.
- **Disk space: approximately 18 KB** for the Linux executable and approximately 45 KB for the Windows executable. The Windows executable is statically linked, meaning that the required libraries are included in the executable.
- **No external dependencies.** The project does not use ncurses (a common terminal-display library), the C++ Standard Template Library (STL, which provides containers and other utilities), or a graphical user-interface library. The terminal itself handles the display.

These figures are approximate and depend on the build environment and compiler options. They describe the current implementation, not guaranteed limits for every file or system.

## 2. Building the Project

### 2.1 Requirements

Install the tools required to compile the project for your operating system.

| Operating system | Installation |
|---|---|
| Debian / Ubuntu | `sudo apt install build-essential cmake git` |
| Fedora | `sudo dnf install gcc-c++ cmake make git` |
| Arch Linux | `sudo pacman -S base-devel cmake git` |
| Windows (GCC) | Install MSYS2. In the UCRT64 terminal, run: `pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja git`. Then add `C:/msys64/ucrt64/bin` to `PATH`. |
| Windows (MSVC) | Install Visual Studio Build Tools and select the **Desktop development with C++** workload. |

**Terms used in this section**

- **CMake** reads `CMakeLists.txt` and generates the files needed to build the project.
- **Ninja** is a build tool that runs the compilation steps.
- **GCC** (from the GNU Project) and **MSVC** (Microsoft's compiler) are programs that translate source code into executable files.
- **MSYS2** provides a Unix-like development environment on Windows, including GCC and other tools.
- **PATH** is the list of folders in which the operating system looks for programs when you run a command.

### 2.2 Build and run commands

Run the following commands from the root directory of the project:

```sh
cmake -S . -B build -G Ninja
cmake --build build
./build/Recludium filename.txt
```

On Linux, `-G Ninja` is optional if you want to use CMake's default generator. On Windows, the executable is `build/Recludium.exe`.

To create a debug build, add `-DCMAKE_BUILD_TYPE=Debug` to the first command:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
```

The configuration command (the first command) normally only needs to be run once. After that, use `cmake --build build` whenever you want to rebuild the project.

### 2.3 Compiler and linker options

`CMakeLists.txt` automatically selects the appropriate platform-specific source file (`platform_win.cpp` or `platform_posix.cpp`) and applies options intended to reduce executable size.

- **GCC / Clang:** `-Os -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections`. In Release builds, linking also uses `--gc-sections` and `-s` to remove unused sections and symbol information.
- **MinGW:** static linking (`-static`) is enabled so that the executable does not depend on external MinGW DLLs.
- **MSVC:** `/O1 /GR- /GL`, with `/LTCG /OPT:REF /OPT:ICF` at link time.
- **Warnings:** `-Wall -Wextra` (or `/W4` with MSVC) are enabled.

**Terms used in this section**

- A **Release** build is optimised for normal use. A **Debug** build is generally slower but includes settings that make it easier to investigate problems with a debugger.
- **Exceptions** are a C++ mechanism for reporting and handling errors. **RTTI** (Run-Time Type Information) is information about object types that can be used while a program is running. Both are disabled to reduce overhead and executable size.
- **Linking** is the build stage that combines compiled code and required libraries into an executable. Here, the linker also removes unused code (`--gc-sections`) and symbol information (`-s`) in Release builds.
- **Static linking** includes the required libraries in the executable instead of relying on separate library files at runtime.

## 3. Project Architecture

The source code is divided into the following files:

```text
src/
  main.cpp             editor state, rendering, keyboard input and file handling
  buffer.h / .cpp      gap buffer
  keys.h               shared key codes
  platform.h           the only interface to the operating system
  platform_posix.cpp   Linux (and macOS later): termios + ANSI sequences
  platform_win.cpp     Windows: Console API + ANSI sequences
CMakeLists.txt
```

**Terms used in this section**

- **POSIX** is a family of standards for Unix-like operating systems, including Linux and macOS.
- **termios** is the POSIX interface used to configure terminal behaviour.
- **ANSI escape sequences** are byte sequences beginning with the `ESC` character (code 27). They instruct a terminal to perform actions such as moving the cursor, clearing part of the screen or changing text appearance.
- The **Windows Console API** is the set of Windows functions used to control a console window.
- A **gap buffer** is the data structure used to store the document's text. It is explained in [§6](#6-the-text-buffer-bufferh--buffercpp).

**The main architectural rule:** only `platform_posix.cpp` and `platform_win.cpp` may include operating-system-specific headers such as `<windows.h>` or `<termios.h>`. All other code—the text buffer, rendering and editing logic—must remain independent of the operating system. Porting the POSIX implementation to macOS should therefore mainly involve compiling and testing `platform_posix.cpp` on macOS.

### Dependency overview

```text
main.cpp ──> buffer.h       (data structure)
    │  └───> keys.h         (key codes)
    └──────> platform.h ──> platform_posix.cpp OR platform_win.cpp
```

## 4. The Platform Layer (`platform.h`)

The platform layer provides a common interface between the editor and the operating system. The rest of the editor calls these functions instead of using operating-system-specific APIs directly.

```cpp
bool term_enter_raw();                  // raw mode + alternate screen
void term_leave_raw();                  // restore terminal (idempotent)
bool term_size(int* rows, int* cols);   // terminal dimensions
int  term_read_key();                   // blocking; returns a keyboard event
void term_write(const char* p, size_t n); // writes UTF-8 / ANSI bytes
```

**Terms used in this section**

- **Raw mode** changes the terminal so that key presses are sent to the program immediately, without the terminal echoing the characters or handling line editing. The editor handles those tasks itself.
- The **alternate screen** is a separate terminal screen used while the editor is running. When the editor exits, the terminal can restore the screen that was visible beforehand.
- **UTF-8** is a character encoding that uses between one and four bytes per Unicode character. Basic ASCII characters use one byte.
- A **Unicode code point** is the number assigned to a character by the Unicode standard.
- A function is **idempotent** if calling it more than once has the same overall effect as calling it once.

| Function | Purpose |
|---|---|
| `term_enter_raw` | Disables terminal echo and line editing, then switches to the alternate screen. Registers `term_leave_raw` with `atexit`. Returns `false` if standard input is not an interactive terminal. |
| `term_leave_raw` | Shows the cursor again, leaves the alternate screen and restores the original terminal settings. It can safely be called more than once. |
| `term_size` | Returns the number of terminal rows and columns. If it cannot determine the dimensions, it returns 24 × 80. |
| `term_read_key` | Blocks until a keyboard event is available. Returns a Unicode code point, a special key (see [§5](#5-key-codes-keysh)), `KEY_RESIZE` or `KEY_EOF`. |
| `term_write` | Writes a block of bytes to the terminal output, handling partial writes. |

### 4.1 POSIX implementation

The POSIX implementation is used on Linux and is intended to support macOS as well.

- **Raw mode:** `termios` is configured with `ECHO`, `ICANON`, `ISIG`, `IEXTEN`, `IXON`, `ICRNL` and `OPOST` disabled. `VMIN=1` and `VTIME=0` make reads block until input is available.
- **Input:** `poll()` is followed by `read()`, using a small 256-byte buffer. This allows one system call to provide multiple key presses, as can happen when text is pasted.
- **Escape sequences:** after receiving `ESC`, the program waits 30 ms for following bytes. If none arrive, the key is treated as Escape. Otherwise, the program decodes `ESC [ ...` and `ESC O ...` sequences (arrows, Home, End, Page Up, Page Down and Delete). Modifier keys, such as Ctrl or Shift combined with an arrow key, are ignored; the arrow is treated as an ordinary arrow key.
- **UTF-8:** the first byte indicates how many bytes belong to the character. The sequence is then decoded into a Unicode code point.
- **Terminal resizing:** the `SIGWINCH` signal sets a flag. `sigaction` is installed without `SA_RESTART`, allowing `poll()` to be interrupted.
- **Shutdown:** `SIGTERM` and `SIGHUP` cause the terminal to be restored before the signal is allowed to take effect.

**Terms used in this section**

The following `termios` options control terminal behaviour:

- `ECHO`: displays the characters typed by the user.
- `ICANON`: enables line-based input.
- `ISIG`: converts certain key combinations, such as Ctrl+C and Ctrl+Z, into signals.
- `IXON`: enables the traditional Ctrl+S / Ctrl+Q flow-control behaviour, which pauses and resumes terminal output.
- `ICRNL`: converts carriage-return input, commonly associated with the Enter key.
- `OPOST`: enables output processing, such as newline conversion.
- `IEXTEN`: enables additional terminal input processing.

A **system call** is a request made by a program to the operating-system kernel, for example to read or write data. A **signal** is a notification sent to a process. `SIGWINCH` indicates that the terminal window has changed size; `SIGTERM` and `SIGHUP` indicate termination-related events. `SA_RESTART` is an option that automatically restarts certain system calls interrupted by a signal. It is deliberately not enabled here.

### 4.2 Windows implementation

- **Input:** `ReadConsoleInputW` reads keyboard events in UTF-16. Surrogate pairs are combined into a single Unicode code point. `ENABLE_PROCESSED_INPUT` is disabled, so Ctrl+C is received as character 3 instead of automatically closing the program.
- **Output:** `ENABLE_VIRTUAL_TERMINAL_PROCESSING` is enabled (Windows 10 or later), and the console output code page is set to `CP_UTF8`. The original settings are restored when the editor exits.
- **Special keys:** Windows virtual-key codes (`VK_*`) are translated into the editor's shared key codes. `VK_BACK` becomes `KEY_BACKSPACE`.
- **AltGr:** AltGr combinations are deliberately not filtered out. On AZERTY keyboards, AltGr is reported as Ctrl+Alt and is used to type characters such as `@`, `#`, `{`, `}`, `[` and `]`.
- **Terminal resizing:** `WINDOW_BUFFER_SIZE_EVENT` is converted into `KEY_RESIZE`.

**Terms used in this section**

- **UTF-16** is the Unicode encoding used internally by Windows APIs. It uses 16-bit code units. Characters outside the Basic Multilingual Plane, including many emoji, require two code units; this pair is called a **surrogate pair**.
- A **code page** maps byte values to characters. `CP_UTF8` selects UTF-8.
- `VK_*` values are Windows virtual-key codes.
- **AltGr** is the right-hand Alt key, used on many keyboard layouts (including French AZERTY) to type additional characters such as `@`, `#`, `{`, `}`, `[` and `]`.

## 5. Key Codes (`keys.h`)

A keyboard event is represented by an `int`.

| Value | Meaning |
|---|---|
| `0` to `0x10FFFF` | Unicode code point. Ctrl+letter combinations are received as values `1` to `26`. |
| `>= KEY_SPECIAL_BASE` (`0x110000`) | Special key: `KEY_UP`, `KEY_DOWN`, `KEY_LEFT`, `KEY_RIGHT`, `KEY_HOME`, `KEY_END`, `KEY_PGUP`, `KEY_PGDN`, `KEY_DELETE`, `KEY_RESIZE` or `KEY_NONE`. |
| `KEY_EOF` (`-1`) | Input has closed or an error has occurred; the editor exits. |

Useful constants include `KEY_ENTER` (13), `KEY_TAB` (9), `KEY_ESC` (27), `KEY_BACKSPACE` (127), `KEY_CTRL_O` (15), `KEY_CTRL_Q` (17), `KEY_CTRL_S` (19) and `KEY_CTRL_X` (24). `KEY_NONE` indicates an unrecognised sequence, which the editor simply ignores.

## 6. The Text Buffer (`buffer.h` / `buffer.cpp`)

### 6.1 How the gap buffer works

The document is stored in a single array of bytes. A free area—the **gap**—is kept at the current editing position. Inserting or deleting text at the cursor therefore does not require the existing text to be shifted. Moving the gap to a different position requires a single `memmove`.

`memmove` is a standard C library function that copies a block of memory from one location to another. Unlike some simpler copy operations, it also works when the source and destination regions overlap.

```text
[ text before the gap ][ ........ free space ........ ][ text after the gap ]
0                    gap_start                     gap_end              cap
```

The buffer is represented by the following structure:

```cpp
struct Buffer {
    char*  data;       // allocated memory
    size_t cap;        // total allocated capacity
    size_t gap_start;  // first byte of the gap
    size_t gap_end;    // first byte after the gap
};
```

The text length is calculated as:

```text
cap - (gap_end - gap_start)
```

To read the byte at logical index `i`, the implementation uses:

```text
data[i < gap_start ? i : i + gap_size]
```

Here, `gap_size` means `gap_end - gap_start`. The logical index refers to the document text, not directly to the underlying array position.

### 6.2 Buffer functions

| Function | Purpose | Cost |
|---|---|---|
| `buf_init` | Allocates 1 KB and makes the entire allocation the initial gap. | O(1) |
| `buf_free` | Releases the allocated memory. | O(1) |
| `buf_len` | Returns the length of the text. | O(1) |
| `buf_at` | Returns the byte at a given index. | O(1) |
| `buf_reserve` | Ensures that at least N bytes of gap space are available. Doubles the capacity when necessary. | O(n) when growing; infrequent |
| `buf_insert` | Inserts N bytes at a position. | O(1) at the gap; otherwise requires `memmove` |
| `buf_delete` | Deletes N bytes after a position. Deleted bytes are absorbed into the gap. | O(1) at the gap; otherwise requires `memmove` |

**Understanding the Cost column:** `O(1)` means constant time: the operation takes approximately the same amount of time regardless of document size. `O(n)` means the time required grows in proportion to the size `n` of the text.

**Invariants:** `gap_start <= gap_end <= cap`, and `data != nullptr` after `buf_init`. `buf_insert` returns `false` if the position is outside the text or if memory allocation fails.

## 7. The Editor (`main.cpp`)

### 7.1 Editor state

The `Editor` structure groups the editor's state in one place. It contains the text buffer; the cursor position (`cur`, a **byte offset** into the buffer); the terminal dimensions; scrolling positions (`rowoff`, `coloff`); the remembered column for vertical movement (`goal`); the filename; the `dirty` (modified), `crlf` and `quit_warned` flags; the message-bar text; and the output buffer.

**Terms used in this section**

- A **byte offset** is a position measured in bytes from the beginning of the buffer.
- `dirty` indicates that the document has changed since it was last saved.
- `crlf` indicates that the original file used Windows-style line endings, **CR LF** (carriage return followed by line feed), rather than the Unix-style **LF** line ending alone.
- `quit_warned` records whether a warning about unsaved changes has already been displayed.

### 7.2 UTF-8 and display columns

Text is stored as UTF-8. The cursor moves one character at a time: `prev_char` and `next_char` skip UTF-8 continuation bytes (whose bit pattern is `10xxxxxx`).

The display-column calculation (`disp_col`) ignores continuation bytes and expands tab characters to 8 columns (`TABW`).

> **Known limitation:** wide characters, such as Chinese characters and emoji, are currently counted as one display column.

### 7.3 Vertical movement

When the cursor moves up or down, its original horizontal column is stored in `goal`. If the destination line is shorter, the cursor moves to the end of that line. When it reaches a longer line again, it returns to the remembered column. `goal` is reset to `-1` when another key is pressed.

### 7.4 Key handling (`handle_key`)

`handle_key` returns `false` when the editor should exit. Keys are handled as follows:

- A printable character (a Unicode code point greater than or equal to 32, except 127) is converted to UTF-8 by `utf8_encode` and inserted into the buffer.
- Other keys are handled by a `switch` statement. This includes cursor movement, Enter, Tab, Backspace, Delete, saving and exiting.
- Other Ctrl-key combinations are ignored.
- If the user tries to exit while there are unsaved changes, a second press of Ctrl+X (or Ctrl+Q) is required to confirm.

## 8. Rendering

### 8.1 Screen layout (inspired by nano)

The terminal screen is arranged as follows:

```text
line 1           title bar: editor name, filename, "Modified", Ln/Col
lines 2..N-3     document text (empty lines remain empty)
line N-2         message bar, centred and enclosed in brackets
lines N-1 and N  shortcut legend (key labels shown in reverse video)
```

The number of document-text rows is `rows - 4`.

### 8.2 One write per frame

Each screen frame is assembled in a resizable output buffer (`Out`) and then sent using **a single call to `term_write`**. This is an important display optimisation: it reduces flicker and greatly limits the number of system calls. The screen is redrawn only after keyboard input or a terminal resize, never on a timer.

### 8.3 ANSI sequences used

| Sequence | Effect |
|---|---|
| `ESC [ ?1049 h` / `l` | Enter / leave the alternate screen. |
| `ESC [ ?25 l` / `h` | Hide / show the cursor (while drawing). |
| `ESC [ H` | Move the cursor to the top-left corner. |
| `ESC [ K` | Clear from the cursor to the end of the line. |
| `ESC [ 7 m` / `ESC [ m` | Enable reverse video / restore normal display. |
| `ESC [ row ; column H` | Move the cursor to the specified row and column. |

Lines end with CR LF. Because `OPOST` is disabled in raw mode, newline conversion is no longer performed automatically; the editor must explicitly write the carriage return. The final screen row has no trailing newline, preventing the terminal from scrolling.

### 8.4 Scrolling

Before drawing, `rowoff` and `coloff` are adjusted to keep the cursor visible. Lines are clipped to the terminal width, with horizontal scrolling controlled by `coloff`.

## 9. File Handling

- **Opening:** files are opened with `fopen(..., "rb")`, which prevents Windows from automatically translating line endings. The file is read **directly into the buffer's gap**, without a temporary copy. If the file does not exist, the editor treats it as a new file and displays the message `"New file"`.
- **Line endings:** text is stored internally using LF. If the first line ending in the file is CR LF, the `crlf` flag is enabled. Carriage-return bytes are removed when the file is loaded and **written back when the file is saved**.
- **Saving:** files are opened with `fopen(..., "wb")` and written one byte at a time. The result is checked using `fflush`, `ferror` and `fclose`. The editor then displays a success or failure message.

## 10. Keyboard Shortcuts

| Key | Action |
|---|---|
| Arrow keys | Move the cursor. |
| Home / End | Move to the beginning / end of the line. |
| Page Up / Page Down | Move up / down by one page. |
| Backspace / Delete | Delete the character before / after the cursor. |
| Enter / Tab | Insert a line break / tab. |
| Ctrl+O or Ctrl+S | Save. |
| Ctrl+X or Ctrl+Q | Quit (press twice if there are unsaved changes). |

## 11. Coding Conventions

- **Keep the C++ subset simple.** Prefer functions and structures. Avoid complex templates, exceptions (`-fno-exceptions`) and RTTI (`-fno-rtti`).
- **Do not use the STL or `iostream`** (the C++ input/output library). Use only `<stdio.h>`, `<stdlib.h>` and `<string.h>` where possible. This helps keep the executable small and makes memory behaviour explicit.
- **Do not allocate memory for every character.** Keep document text in the gap buffer and reuse a single output buffer between frames.
- **Always check return values** from memory allocation functions (`malloc`, `realloc`) and file operations.
- **Keep the build warning-free.** Resolve all warnings reported by `-Wall -Wextra` before submitting a change.
- **Respect the platform boundary.** Operating-system-specific headers must not be included outside the two `platform_*.cpp` files.

## 12. Known Limitations and Future Improvements

The following table describes current limitations and possible improvements. The items in the final column are proposals, not features that are already implemented.

| Area | Current situation | Possible improvement |
|---|---|---|
| Large files | Each frame scans the whole file to find the cursor line and the first visible line. The cost therefore grows with file size. | Cache a line index and update it incrementally. |
| Rendering | All visible lines are redrawn in every frame. | Compare the current frame with the previous one and redraw only changed lines. |
| Wide characters | Every character is counted as one display column. | Add a Unicode width table covering CJK (Chinese, Japanese and Korean), emoji and combining characters (characters that attach to the previous character without taking an additional display column). |
| Saving | The editor writes directly to the original file. | Save to a temporary file first, then rename it to replace the original. |
| Loading | The entire file is copied into memory. | Consider `mmap` (a system call that maps a file into memory) together with a piece table (a data structure that keeps the original file intact and records edits separately). |
| Signal handling | A very rare race condition between `SIGWINCH` and `poll()` can delay handling a terminal resize until the next key press. | Use `ppoll` or a self-pipe (an internal communication channel that the signal handler writes to in order to wake the waiting process). |
| Missing features | — | Filename prompt (Ctrl+O), search (Ctrl+W), undo / redo, cut / paste (Ctrl+K / Ctrl+U), line numbers, a configuration file and unit tests for the buffer. |

## 13. Contribution Guide

### 13.1 Adding a keyboard shortcut

1. Add the constant to `keys.h` (for example, `KEY_CTRL_W = 23`).
2. Add a `case` to the `switch` statement in `handle_key` (`main.cpp`).
3. Add the shortcut to the legend in `render` if it should be visible to users.

### 13.2 Adding an operating-system-specific service

1. Declare the function in `platform.h`.
2. Implement it in **both** `platform_posix.cpp` and `platform_win.cpp`.
3. Call only the function declared in `platform.h` from the rest of the code.

### 13.3 Porting to macOS

The POSIX implementation is expected to work on macOS. `CMakeLists.txt` already uses `-Wl,-dead_strip` on Apple platforms. The remaining work is to compile and test the application, especially escape-sequence handling in Terminal.app and iTerm2.

### 13.4 Good first tasks for contributors

- Add unit tests (small programs that automatically check an individual function) for the gap buffer: insertion at the beginning, middle and end; deletion; and capacity growth.
- Add shortcut tables and a help screen.
- Implement text search (Ctrl+W).
- Add support for a configuration file.
- Set up continuous integration (automatically running builds and tests whenever changes are submitted) with GitHub Actions, building on `ubuntu-latest` and `windows-latest`.
- Test the editor in different terminals: Windows Terminal, conhost (the Windows Console Host), the older Windows console, GNOME Terminal, xterm and tmux (a tool that allows multiple terminal sessions to share and manage terminal windows).

## 14. References

The following resources informed the design and implementation of the project:

- Craig A. Finseth, *The Craft of Text Editing* (1991): a reference work on text-editor design, including gap buffers.
- Salvatore Sanfilippo (antirez), [kilo](https://github.com/antirez/kilo): a small text editor written in C, demonstrating raw terminal mode and rendering with a single write.
- Paul Williams, [Build Your Own Text Editor](https://viewsourcecode.org/snaptoad/one/build-your-own-text-editor.html): a tutorial that rebuilds kilo step by step.
- [GNU nano](https://www.nano-editor.org/): the editor whose layout and shortcuts inspired `Recludium`.
- ECMA-48, *Control Functions for Coded Character Sets*: the standard defining ANSI control sequences.
- [XTerm Control Sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html): a detailed reference for terminal control sequences.
- Microsoft's [Console Virtual Terminal Sequences](https://learn.microsoft.com/en-us/windows/console/console-virtual-terminal-sequences): documentation for ANSI-style sequences on Windows.
- [`termios(3)`](https://man7.org/linux/man-pages/man3/termios.3.html): the Linux manual page describing terminal configuration.
- [RFC 3629](https://datatracker.ietf.org/doc/html/rfc3629): the UTF-8 specification.
- [Unicode Standard Annex #11 — East Asian Width](https://www.unicode.org/reports/tr11/): information about character display widths, relevant to the limitation described in [§12](#12-known-limitations-and-future-improvements).
- [CMake](https://cmake.org/documentation/), [Ninja](https://ninja-build.org/) and [MSYS2](https://www.msys2.org/): build-tool documentation.

## 15. Acknowledgements

- The authors of nano, kilo and Paul Williams's tutorial, whose work provided useful examples and inspiration.
- The GCC, CMake, Ninja and MSYS2 projects, which make it possible to build the application on Linux and Windows.
- The development team: [names to be added].
