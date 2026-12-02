#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
GAME_DIR="$ROOT_DIR/build_macos/game"
MAP="sp_a1_intro5"
MSAA="0"
PRECOMPILE="${DXVK_PRECOMPILE_SCREEN:-0}"
POS_ARGS=()
for arg in "$@"; do
  case "$arg" in
    --precompile) PRECOMPILE="1" ;;
    --no-precompile) PRECOMPILE="0" ;;
    *) POS_ARGS+=("$arg") ;;
  esac
done
if [ "${#POS_ARGS[@]}" -ge 1 ]; then MAP="${POS_ARGS[0]}"; fi
if [ "${#POS_ARGS[@]}" -ge 2 ]; then MSAA="${POS_ARGS[1]}"; fi

pkill -9 portal2_osx 2>/dev/null || true
sleep 0.5
rm -rf "$GAME_DIR/portal2/console.log" "$ROOT_DIR/build_macos/p2run.log"

cd "$GAME_DIR"
COMMON_ARGS=(+sv_cheats 1 +cl_showfps 2 +mat_vsync 0 +fps_max 0 -mat_antialias "$MSAA" +mat_antialias "$MSAA")
if [ "$MAP" = "menu" ]; then
  EXTRA_ARGS=("${COMMON_ARGS[@]}")
  echo "Starting Portal 2 VULKAN (DXVK-native -> MoltenVK -> Metal) Main Menu (MSAA: ${MSAA}x)"
else
  EXTRA_ARGS=("${COMMON_ARGS[@]}" +map "$MAP")
  echo "Starting Portal 2 VULKAN (DXVK-native -> MoltenVK -> Metal) on map: $MAP (MSAA: ${MSAA}x)"
fi
echo "DXVK HUD enabled (DXVK_HUD=fps,devinfo,api,compiler) | Precompile screen: $PRECOMPILE"
DYLD_FALLBACK_LIBRARY_PATH="/opt/homebrew/lib:${DYLD_FALLBACK_LIBRARY_PATH:-}" \
VK_ICD_FILENAMES="/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json" \
MVK_CONFIG_USE_MTLHEAP=0 \
MVK_CONFIG_SHOULD_MAXIMIZE_CONCURRENT_COMPILATION=1 \
DXVK_PRECOMPILE_SCREEN="$PRECOMPILE" \
DXVK_LOG_LEVEL=warn DXVK_LOG_PATH=none DXVK_HUD=fps,devinfo,api,compiler \
PORTAL2_NO_ALERTS=1 ./portal2_osx \
  -game portal2 \
  -vulkan \
  -fullscreen -w 2560 -h 1600 \
  -novid -condebug -glmdisablemtgl \
  "${EXTRA_ARGS[@]}" > "$ROOT_DIR/build_macos/p2run.log" 2>&1
EXIT_CODE=$?
echo "Portal 2 exited with code $EXIT_CODE"
if [ "$EXIT_CODE" -ne 0 ]; then
  echo "--- Last 30 lines of build_macos/p2run.log ---"
  tail -n 30 "$ROOT_DIR/build_macos/p2run.log"
fi
