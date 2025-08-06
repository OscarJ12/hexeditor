# hexed: Command-Line Hex Editor

## Overview
A cross-platform command-line hex editor in C, designed to rival commercial tools like 010 Editor. Features interactive editing, scriptable automation, and support for large files with a focus on performance and extensibility.

## Features
- Memory-mapped file I/O for large files (multi-GB support)
- Lazy loading with configurable buffer sizes
- Safe write operations with backup/undo
- Read-only mode and file locking
- Configurable hex/ASCII dual-pane view
- Adjustable bytes per row (8, 16, 32)
- Color coding, address display, search highlighting, bookmarks
- Insert/delete bytes, copy/paste, fill, bitwise ops, undo/redo
- Multi-format search: hex, ASCII, regex (optional)
- Data analysis: frequency, entropy, checksums, pattern detection
- Template system for file formats (ELF, PE, ZIP, PNG, JPEG)
- Scripting interface (stubbed, future Lua support)

## Build Instructions

### Dependencies
- **Required:** Standard C99 compiler
- **Optional:**
  - `ncurses` (for enhanced terminal UI)
  - `libpcre` (for regex search)

### Building
```
make
```
The build system will automatically detect optional dependencies using `pkg-config`:
- If `ncurses` is available, a rich UI is enabled.
- If `libpcre` is available, regex search is enabled.

### Example Usage
```
hexed [options] filename
  -r, --readonly     Open in read-only mode
  -o, --offset       Start at specific offset
  -t, --template     Apply template file
  -s, --script       Run script file
```

## Roadmap
1. Basic hex viewer with navigation
2. Core editing operations
3. Search and analysis features
4. Template system implementation
5. Scripting integration and polish

## Directory Structure
```
src/
├── main.c           # Entry point and argument parsing
├── file_io.c        # File operations and memory mapping
├── display.c        # Terminal output and formatting
├── editor.c         # Core editing operations
├── search.c         # Search and pattern matching
├── analysis.c       # Data analysis functions
├── templates.c      # Template parsing and application
├── script.c         # Scripting engine integration
└── utils.c          # Helper functions and utilities

include/
└── hexed.h          # Main header with structures and prototypes
```
