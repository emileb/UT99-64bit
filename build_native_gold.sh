#!/usr/bin/env bash
# Build the native macOS Unreal Gold 226 engine, deploy it into a Gold game
# dir and run it. Needs Homebrew sdl2, openal-soft and libxmp. Usage:
#   ./build_native_gold.sh               # build, deploy, run
#   ./build_native_gold.sh Vortex2.unr   # run with a map URL
#   NORUN=1 ./build_native_gold.sh       # build + deploy only
#   GOLD_DIR=<dir> ./build_native_gold.sh  # game dir (default below)
# Testing without a visible window (vsync blocks): UE_NOVSYNC=1, and
# UE_DEVCMDS="5:shot;8:exit" runs console commands at the given seconds.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${REPO_ROOT}/build_gold"
GOLD_DIR="${GOLD_DIR:-$HOME/Android/GAMES/Sigma/UnrealGold}"
GAME_SYSTEM="${GOLD_DIR}/System"
NUM_JOBS="$(sysctl -n hw.ncpu 2>/dev/null || echo 8)"
BREW=/opt/homebrew/opt

if [[ ! -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
  cmake -S "${REPO_ROOT}/Source" -B "${BUILD_DIR}" -G "Unix Makefiles" \
    -DUNREAL_GOLD=ON \
    -DBUILD_EDITOR=OFF -DBUILD_DCUTIL=OFF -DBUILD_NULLSOUNDDRV=OFF \
    -DUSE_SDL=ON \
    -DSDL2_INCLUDE_DIR=/opt/homebrew/include \
    -DSDL2_LIBRARY="-L/opt/homebrew/lib -lSDL2" \
    -DBUILD_NOPENALDRV=ON \
    -DOPENAL_INCLUDE_DIR="${BREW}/openal-soft/include" \
    -DOPENAL_LIBRARY="-L${BREW}/openal-soft/lib -lopenal" \
    -DLIBXMP_INCLUDE_DIR="${BREW}/libxmp/include" \
    -DLIBXMP_LIBRARY="-L${BREW}/libxmp/lib -lxmp"
fi

cmake --build "${BUILD_DIR}" -j"${NUM_JOBS}"

cp "${BUILD_DIR}"/{Core,Engine,Render,Fire,IpDrv,UPak,NSDLDrv,NOpenGLESDrv,NOpenALDrv}/*.dylib "${GAME_SYSTEM}/"
cp "${BUILD_DIR}/UnrealTournament/UnrealTournament" "${GAME_SYSTEM}/UnrealGold"
echo "Deployed to ${GAME_SYSTEM}"

# Point the retail Unreal.ini at the SDL/GLES/OpenAL drivers; keep the original.
INI="${GAME_SYSTEM}/Unreal.ini"
[[ -f "${INI}.orig" ]] || cp "${INI}" "${INI}.orig"
python3 -I - "${INI}" <<'PYEOF'
import re, sys
path = sys.argv[1]
text = open(path, encoding="latin-1").read().replace("\r\n", "\n")
def put(section, key, value):
    global text
    head = "[%s]\n" % section
    if head not in text:
        text += "\n" + head
    start = text.index(head) + len(head)
    end = text.find("\n[", start)
    end = len(text) if end < 0 else end + 1
    body = text[start:end]
    line = "%s=%s\n" % (key, value)
    if re.search(r"(?m)^%s=" % re.escape(key), body):
        body = re.sub(r"(?m)^%s=.*\n?" % re.escape(key), line, body, count=1)
    else:
        body = line + body
    text = text[:start] + body + text[end:]
for k in ("GameRenderDevice", "WindowedRenderDevice", "RenderDevice"):
    put("Engine.Engine", k, "NOpenGLESDrv.NOpenGLESRenderDevice")
put("Engine.Engine", "ViewportManager", "NSDLDrv.NSDLClient")
put("Engine.Engine", "AudioDevice", "NOpenALDrv.NOpenALAudioSubsystem")
put("Engine.GameEngine", "UseSound", "True")
if "[NSDLDrv.NSDLClient]" not in text:
    for k, v in (("WindowedViewportX", "1280"), ("WindowedViewportY", "720"), ("WindowedColorBits", "32"),
                 ("FullscreenViewportX", "1920"), ("FullscreenViewportY", "1080"), ("FullscreenColorBits", "32"),
                 ("Brightness", "0.500000"), ("CaptureMouse", "True"), ("StartupFullscreen", "False"),
                 ("TextureDetail", "High"), ("SkinDetail", "High"), ("Decals", "True")):
        put("NSDLDrv.NSDLClient", k, v)
open(path, "w", encoding="latin-1").write(text)
PYEOF

# Retail Gold inverts mouse pitch (DefUser.ini bInvertMouse=True); turn it off once.
USERINI="${GAME_SYSTEM}/User.ini"
if [[ -f "${USERINI}" && ! -f "${USERINI}.orig" ]]; then
  cp "${USERINI}" "${USERINI}.orig"
  sed -i '' 's/^bInvertMouse=True/bInvertMouse=False/' "${USERINI}"
fi

if [[ "${NORUN:-0}" == "1" ]]; then
  exit 0
fi

pkill -x UnrealGold 2>/dev/null || true
sleep 0.5
cd "${GAME_SYSTEM}"
exec ./UnrealGold "$@" -log
