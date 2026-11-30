
# Alya

<img width="1600" height="865" alt="alya" src="https://github.com/user-attachments/assets/c4bd0dfc-c112-4a8a-b7f8-e4c37685a767" />

A native C++20 code editor built on GLFW, OpenGL, and Dear ImGui's `ImDrawList`. All UI panels, controls, and text surfaces are drawn directly with `ImDrawList` primitives without standard widget windows. Targets Windows and Linux.

## Overview

- **Text Engine**: Piece table buffer with line indexing, full undo/redo history, UTF-8 cursor navigation, clipboard operations, and live external file reload (`reload_if_changed_externally`).
- **Syntax Highlighting**: Line-stateful tokenizer with automatic extension/filename detection for C, C++, Assembly, Rust, Zig, Go, Java, C#, Swift, Kotlin, Objective-C, Python, JavaScript, TypeScript, PHP, Ruby, Lua, Perl, HTML, CSS, SQL, Bash/Zsh, PowerShell, Batch/CMD, AppleScript, CMake, Makefile, Dockerfile, JSON, YAML, TOML, XML, INI, GLSL, HLSL, and Markdown.
- **Editing**: Language-aware bracket/quote auto-closing, selection wrapping, smart indentation, find bar with multi-match highlighting and match counter (`Ctrl+F`), and a draggable vertical scrollbar.
- **Workspace & UI**: Explorer sidebar with inline file/folder creation, right-click context menu, `F2` rename, OS-backed directory change watching (`FindFirstChangeNotificationW` on Windows, `inotify` on Linux), quick open / command palette (`Ctrl+P` / `Ctrl+Shift+P`), live color customizer (`Ctrl+T`), settings modal (`Ctrl+,`), and persistent `alya.cfg` configuration.

## Directory Structure

```text
.
├── CMakeLists.txt
├── LICENSE
├── README.md
└── src
    ├── main.cpp
    ├── app
    │   ├── application.cpp
    │   └── application.hpp
    ├── assets
    │   └── logo_data.hpp
    ├── core
    │   ├── anim.hpp
    │   ├── config.cpp
    │   ├── config.hpp
    │   ├── types.hpp
    │   └── utf8.hpp
    ├── editor
    │   ├── document.cpp
    │   ├── document.hpp
    │   ├── editor_view.cpp
    │   ├── editor_view.hpp
    │   ├── piece_table.cpp
    │   ├── piece_table.hpp
    │   ├── syntax.cpp
    │   └── syntax.hpp
    ├── platform
    │   ├── alya.ico
    │   ├── alya.rc
    │   ├── platform.hpp
    │   ├── platform_linux.cpp
    │   └── platform_win32.cpp
    ├── theme
    │   ├── theme.cpp
    │   └── theme.hpp
    └── ui
        ├── command_palette.cpp
        ├── command_palette.hpp
        ├── draw.cpp
        ├── draw.hpp
        ├── help_modal.cpp
        ├── help_modal.hpp
        ├── settings_panel.cpp
        ├── settings_panel.hpp
        ├── sidebar.cpp
        ├── sidebar.hpp
        ├── statusbar.cpp
        ├── statusbar.hpp
        ├── tabs.cpp
        ├── tabs.hpp
        ├── text_input.hpp
        ├── theme_panel.cpp
        ├── theme_panel.hpp
        ├── titlebar.cpp
        ├── titlebar.hpp
        ├── tooltip.cpp
        └── tooltip.hpp
```

## Building

CMake fetches `glfw` (`3.4`) and `imgui` (`v1.91.8`) automatically during configuration.

### Windows

Requirements:
- CMake 3.24+
- MSVC with C++20 support (Visual Studio 2022 or newer) or MinGW-w64

```powershell
cmake -B build -S .
cmake --build build --config Release --parallel
.\build\Release\Alya.exe
```

### Linux

Requirements:
- CMake 3.24+
- GCC 11+ or Clang 14+ with C++20 support
- OpenGL and X11/Wayland development libraries required by GLFW
- `zenity` or `kdialog` (optional at runtime for native file/folder dialogs)

Ubuntu / Debian dependencies:

```bash
sudo apt install build-essential cmake git libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev zenity
```

Build and run:

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/Alya
```

You can optionally pass a file or directory path on startup:

```bash
./build/Alya /path/to/project
```

## Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+P` | Quick open file |
| `Ctrl+Shift+P` | Command palette |
| `Ctrl+N` / `Ctrl+W` | New file / Close tab |
| `Ctrl+O` / `Ctrl+K` | Open file / Open folder |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / Save as |
| `Ctrl+F` | Find in active file |
| `F2` | Rename active file |
| `Ctrl+B` | Toggle Explorer sidebar |
| `Ctrl+,` | Open settings |
| `Ctrl+T` | Open theme and color editor |
| `Ctrl+D` | Duplicate current line |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo |
| `Ctrl+=` / `Ctrl+-` | Increase / Decrease font size |
| `Ctrl+Tab` | Switch tabs |
| `F1` | Open help and shortcuts |

## License

Released under the [MIT License](LICENSE).
