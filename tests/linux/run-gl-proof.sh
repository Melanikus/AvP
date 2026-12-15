#!/usr/bin/env bash
# run-gl-proof.sh: builds and runs the OpenGL renderer's first picture (tests/linux/gl_triangles_proof.cpp), on Linux (32-bit gcc, libx11-dev:i386
# and libgl-dev:i386, and an X display). Written 2026-12-15 for the AvP port (GL sub-MVP 2).
#
#   bash tests/linux/run-gl-proof.sh [arguments for the program: --hidden, --frames N, --picture file.ppm]
#
# With no arguments the window is shown and runs until it is closed (or Escape). The program is built into a folder of its own under $TMPDIR (or
# /tmp), which is left there.
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"
out="${TMPDIR:-/tmp}/avp-gl-proof"
mkdir -p "$out"

inc=""
for d in 3dc 3dc/video 3dc/avp 3dc/avp/support 3dc/avp/win95 3dc/avp/win95/frontend 3dc/avp/win95/gadgets 3dc/include 3dc/win95 win32 \
	dependencies/libbinkdec/include dependencies/libsmackerdec/include posix/include posix; do
	inc="$inc -I$root/$d"
done

# the same settings as CMakeLists.txt: 32-bit, SSE2, unsigned char, no fused multiply-add, 64-bit files and times
flags="-std=gnu++17 -m32 -msse2 -mfpmath=sse -funsigned-char -ffp-contract=off -w -DNDEBUG -DUSE_OPENAL -DUSE_NULL_RENDERER -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64"

g++ $flags $inc "$root/tests/linux/gl_triangles_proof.cpp" "$root/3dc/render_gl.cpp" "$root/3dc/VertexBuffer.cpp" "$root/3dc/IndexBuffer.cpp" \
	"$root/3dc/VertexDeclaration.cpp" "$root/posix/platform_window_x11.cpp" -lX11 -lGL -o "$out/gl_triangles_proof" || { echo "gl_triangles_proof did not build"; exit 1; }

"$out/gl_triangles_proof" "$@"
