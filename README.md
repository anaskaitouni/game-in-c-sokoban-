# Sokoban — C / SDL3

A classic Sokoban puzzle game built in C using SDL3, featuring three difficulty levels, a particle system, animated menus, and a custom bitmap font renderer.

## Gameplay

Push all boxes onto the green target squares to complete the level. Boxes can only be pushed (not pulled), and you can only push one box at a time.

## Screenshots / Visual Style

- Warm brown/orange warehouse aesthetic
- Animated space background with particles and twinkling stars
- Pixel-art card-based difficulty selection menu
- Custom 5×7 bitmap matrix font for all text

## Controls

| Key | Action |
|---|---|
| `Arrow Keys` / `WASD` | Move player / Navigate menu |
| `Enter` / `Space` | Confirm selection |
| `1` / `2` / `3` | Directly start Easy / Medium / Hard |
| `R` | Restart current level |
| `Escape` | Return to menu / Quit |

## Tile Legend

| Color | Tile |
|---|---|
| Blue | Player |
| Brown/Orange | Box |
| Green | Target |
| Gold/Yellow | Box on Target (goal!) |
| Brown | Wall |

## Levels

| Difficulty | Boxes | Description |
|---|---|---|
| Easy | 3 | Simple intro puzzle |
| Medium | 4 | Multi-room challenge |
| Hard | 6 | Complex layout with many obstacles |

Levels are defined in `levels.h` using standard Sokoban notation:

```
# = Wall    @ = Player    $ = Box    . = Target    (space) = Floor
```

## Project Structure

```
├── main.c          # Game logic, input, rendering, main loop
├── game.h          # Structs, enums, constants, function declarations
├── graphics.c      # Particle system, bitmap font, background rendering
├── graphics.h      # Graphics function declarations
├── levels.h        # Level data for all three difficulties
├── menu.h          # Menu/win screen declarations
├── SDL3.dll        # SDL3 runtime (Windows)
├── .vscode/
│   ├── tasks.json              # VS Code build task
│   └── c_cpp_properties.json  # IntelliSense config
```

## Dependencies

- [SDL3](https://github.com/libsdl-org/SDL) — window, renderer, input
- Standard C libraries: `stdio.h`, `stdlib.h`, `string.h`, `math.h`, `time.h`

## Building

### Prerequisites

- GCC (via [MSYS2/UCRT64](https://www.msys2.org/) on Windows)
- SDL3 headers and libraries

### VS Code (Windows)

The project includes a pre-configured build task. Open the project folder in VS Code and press `Ctrl+Shift+B` to build.

The default compiler path is:
```
C:\msys64\ucrt64\bin\gcc.exe
```
Update `.vscode/c_cpp_properties.json` if your GCC is installed elsewhere.

### Manual (GCC)

```bash
gcc -o sokoban main.c graphics.c -I./include -L./lib -lSDL3 -lm
```

Make sure `SDL3.dll` is in the same directory as the executable on Windows.

### SDL3 Include Path

The project expects SDL3 headers at:
```
C:/SDL/x86_64-w64-mingw32/include
```
Adjust `.vscode/c_cpp_properties.json` to match your SDL3 installation path.

## Architecture

The game is driven by a central `Game` struct that holds all state: window, renderer, current level, particles, stars, and menu selection. The main loop runs at ~60 FPS and dispatches to one of three render functions based on `GameState`:

- `STATE_MENU` → `renderMenu()`
- `STATE_GAME` → `renderGame()`
- `STATE_WIN` → `renderWin()`

Player movement and box pushing logic live in `movePlayer()`, which also tracks how many boxes are on targets. `checkWin()` compares that count against the total number of targets.
