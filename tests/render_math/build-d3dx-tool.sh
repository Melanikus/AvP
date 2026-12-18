#!/usr/bin/env bash
# build-d3dx-tool.sh: builds tests/render_math/d3dx_golden_tool.exe with Microsoft's compiler, 32-bit (as the game is), and says where it is. Written 2026-12-15 for
# the AvP port. Windows only, from Git Bash.
#
#   bash tests/render_math/build-d3dx-tool.sh [fp-mode]       fp-mode: precise (the default), fast (what the game's Release build uses) or strict
#
# It needs Visual Studio's compiler (the one the game builds with) and the folder of D3DX's headers and d3dx9.lib that the game builds with (AVP_LIBS: the folder
# that has include/dxsdk-d3dx and lib/d3dx9.lib, the same one tools/build-game.sh uses). It builds in AVP_RENDER_MATH_OUT (default: render-math-tool in the system's
# temporary folder, outside the repository) and downloads nothing. It runs the compiler itself, with the include and library folders written out below, so no
# Visual Studio script is run and the environment is never printed.
set -eu

here="$(cd "$(dirname "$0")" && pwd)"
tree="$(cd "$here/../.." && pwd)"
fp="${1:-precise}"
libs="${AVP_LIBS:-}"
out="${AVP_RENDER_MATH_OUT:-${TMPDIR:-/tmp}/render-math-tool}"
vc="/c/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025"
sdk="/c/Program Files (x86)/Windows Kits/10"
sdkver="10.0.26100.0"

case "$fp" in
	precise | fast | strict) ;;
	*) echo "build-d3dx-tool.sh: fp-mode is precise, fast or strict" >&2; exit 2 ;;
esac

[ -n "$libs" ] || { echo "build-d3dx-tool.sh: set AVP_LIBS to the folder that has include/dxsdk-d3dx and lib/d3dx9.lib" >&2; exit 2; }
[ -f "$libs/include/dxsdk-d3dx/d3dx9.h" ] || { echo "build-d3dx-tool.sh: no D3DX headers in $libs/include/dxsdk-d3dx" >&2; exit 2; }
[ -f "$libs/lib/d3dx9.lib" ] || { echo "build-d3dx-tool.sh: no d3dx9.lib in $libs/lib" >&2; exit 2; }
[ -f "$vc/bin/Hostx64/x86/cl.exe" ] || { echo "build-d3dx-tool.sh: no cl.exe in $vc/bin/Hostx64/x86" >&2; exit 2; }
mkdir -p "$out/$fp"

w() { cygpath -w "$1"; }

export INCLUDE="$(w "$vc/include");$(w "$sdk/Include/$sdkver/ucrt");$(w "$sdk/Include/$sdkver/um");$(w "$sdk/Include/$sdkver/shared")"
export LIB="$(w "$vc/lib/x86");$(w "$sdk/Lib/$sdkver/ucrt/x86");$(w "$sdk/Lib/$sdkver/um/x86");$(w "$libs/lib")"
export PATH="$vc/bin/Hostx64/x86:$vc/bin/Hostx64/x64:$PATH"
export MSYS_NO_PATHCONV=1

cd "$out/$fp"

# The tool is built WITHOUT USE_D3D9, so that render_math.h gives it the plain structs; d3dx_ops.cpp reads D3DX's own headers.
"$vc/bin/Hostx64/x86/cl.exe" /nologo /std:c++17 /EHsc /MD /J /W3 /O2 /arch:SSE2 "/fp:$fp" /DNDEBUG /D_CRT_SECURE_NO_DEPRECATE \
	"/I$(w "$tree/avpx/engine/core")" "/I$(w "$tree/avpx/engine/files")" "/I$(w "$tree/avpx/engine/film")" "/I$(w "$tree/avpx/engine/maths")" "/I$(w "$tree/avpx/engine/network")" "/I$(w "$tree/avpx/engine/sound")" "/I$(w "$tree/avpx/engine/text")" "/I$(w "$tree/avpx/engine/world")" "/I$(w "$tree/avpx/game/alien-paths")" "/I$(w "$tree/avpx/game/hud")" "/I$(w "$tree/avpx/game/level-objects")" "/I$(w "$tree/avpx/game/levels")" "/I$(w "$tree/avpx/game/main")" "/I$(w "$tree/avpx/game/menus")" "/I$(w "$tree/avpx/game/player")" "/I$(w "$tree/avpx/game/weather-water")" "/I$(w "$tree/avpx/platform/linux")" "/I$(w "$tree/avpx/platform/shared")" "/I$(w "$tree/avpx/platform/windows")" "/I$(w "$tree/avpx/renderer/direct3d9")" "/I$(w "$tree/avpx/renderer/opengl")" "/I$(w "$tree/avpx/renderer/shared")" "/I$(w "$tree/avpx/testing/support")" "/I$(w "$tree/tests/render_math")" "/I$(w "$libs/include/dxsdk-d3dx")" \
	"$(w "$tree/tests/render_math/d3dx_golden_tool.cpp")" "$(w "$tree/tests/render_math/d3dx_ops.cpp")" "$(w "$tree/avpx/renderer/shared/render_math.cpp")" \
	/Fe:d3dx_golden_tool.exe /link d3dx9.lib d3d9.lib

echo "built: $out/$fp/d3dx_golden_tool.exe"
