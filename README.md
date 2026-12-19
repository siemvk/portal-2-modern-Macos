> [!NOTE]
> I lost my gemini sub so this project is on hold until i have more tokens to burn.
> Please report any bugs you find and if you make a PR I will take the time to review!

# Portal 2 — Native Apple Silicon (ARM64) macOS Slopport

> [!CAUTION]
> **AI SLOP WARNING**
> This port was vibe-coded / agent-ported at breakneck speed from the leaked 32-bit Portal 2 source tree to **native 64-bit ARM64 macOS (Apple Silicon)** with zero regard for upstream cleanliness. Expect cursed 64-bit casts, duct-taped stubs, `#if 0` crimes, and "it compiles and runs so ship it" energy. Do **not** use this as a reference for clean C++ engineering.

## What Actually Works

Surprisingly, a lot of the game is genuinely playable natively on Apple Silicon (no Rosetta, no Wine, no Crossover):

- **Native ARM64 macOS binaries** (`portal2_osx`, `engine.dylib`, `client.dylib`, `server.dylib`, `materialsystem.dylib`, `stdshader_dx9.dylib`, `scenefilecache.dylib`, etc.) built via [build_macos.py](build_macos.py).
- **Dual Renderer: OpenGL (ToGL) & Vulkan (DXVK-native → MoltenVK → Metal):**
  - Switch in-game under **Options → Video → Advanced → RENDERER** (cleanly saves & restarts from your current position).
  - Full in-game **Video / Advanced Video** settings (resolution, fullscreen/windowed, MSAA, filtering, detail, **FPS Overlay**: `Off` / `In-Game` / `Native HUD`).
- **Packaged macOS App (`Portal 2.app`)** with persistent saves in `~/Library/Application Support/Portal 2/SAVE` and auto-linked retail Steam assets.
- **Real 64-bit Physics via [VPhysics-Jolt](https://github.com/misyltoad/VPhysics-Jolt) (`JoltPhysics`)** replacing the missing 32-bit Havok `vphysics` (local fixes tracked in [patches/vphysics-jolt.patch](patches/vphysics-jolt.patch) and auto-applied by `build_macos.py`):
  - Cubes, gravity, picking up/dropping cubes (`E`), on-demand cube droppers, disappearing light bridges
  - Floor buttons, pedestal buttons, triggers, elevators & level transitions
  - Walking/shooting through portals
- **Choreographed scenes (`scenes.image`)** fixed for 64-bit (`CRC32_t` stride bug), so dialogue, subtitles, and scripted sequences (Wheatley, GLaDOS wakeup, etc.) actually play.
- **Native Retina fullscreen** support, SDL relative mouse input, and working audio (`vaudio_drmp3`).
- **Chapter 1–3+** playable; more chapters mostly just need testing.

## Known Limitations / Quirks

- **No Bink video** (`g_pBIK` is `NULL`-guarded; elevator/background `.bik` screens don't play video).
- **No Steam / Co-op / Puzzle Maker** (`-UPORTAL2_PUZZLEMAKER`, `NO_STEAM`).
- **Must pass `-glmdisablemtgl`** on Apple Silicon macOS to avoid random `GLEngine` MTGL startup heap-corruption crashes (already handled in `Portal 2.app` and the launch scripts).

## Building

Requires Xcode Command Line Tools, Homebrew (`sdl2`, `freetype`, `fontconfig`, `jpeg-turbo`, `libpng`, plus `molten-vk` & `vulkan-loader` for Vulkan), a local Steam install of Portal 2 (retail assets are symlinked automatically), and `VPhysics-Jolt` cloned into `thirdparty/vphysics-jolt`:

```bash
# 1. Clone VPhysics-Jolt (pinned to upstream 4c9016b; build_macos.py auto-applies patches/vphysics-jolt.patch)
git clone --recursive https://github.com/misyltoad/VPhysics-Jolt.git thirdparty/vphysics-jolt
git -C thirdparty/vphysics-jolt checkout 4c9016b
git -C thirdparty/vphysics-jolt submodule update --init --recursive

# 2. Build all targets + package build_macos/Portal 2.app
python3 build_macos.py all app

# Incremental rebuilds
python3 build_macos.py server client engine vphysics app

# Optimized release build (-O3 -mcpu=native)
python3 build_macos.py --opt -f all app
```

## Running

- **macOS App:** Open `build_macos/Portal 2.app` (or drag it to `/Applications`). Saves persist in `~/Library/Application Support/Portal 2/SAVE`. Set `PORTAL2_STEAM_DIR` if your Steam Portal 2 install isn't in the default path.
- **CLI Launchers:**

```bash
# Interactive level selector (auto-links Steam assets & respects saved video/renderer settings)
./start-test.sh

# Launch a specific map directly
./start-test.sh sp_a2_bridge_intro

# Benchmark launchers (2560x1600 fullscreen, uncapped FPS)
./start-vulkan.sh sp_a1_intro5   # Vulkan (DXVK_HUD enabled)
./start-fullres.sh sp_a1_intro5  # OpenGL
```
