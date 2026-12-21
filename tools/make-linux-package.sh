#!/usr/bin/env bash
# make-linux-package.sh: THE LINUX 64-BIT PACKAGE, built, packed, opened again and checked: the one script game-build.yml (every pull request) and release.yml (a release) both run, so a release makes the package a pull request
# has already made. Written 2026-12-21 for the AvP port; it holds, in one place and in this order, what the job build-the-linux-64-bit-package of game-build.yml held in eleven steps of its own.
#
#   bash tools/make-linux-package.sh [--install-pinned-packages] --pinned-sources <folder> --licences <folder> --out <folder> --name <file name> [--version <version>]
#
#   --pinned-sources  the folder the Windows build of the same run kept (the three pinned archives in downloads/, the headers of the libraries we patch in include/)
#   --licences        the licences folder of the Windows package of the same run (the licence texts, and OpenAL Soft's source with them)
#   --out             where the archive and the debug text are left: <out>/<name> and <out>/avpx-<the commit's first 12 letters>.debug. It is made if it is not there.
#   --name            the archive's file name: letters, digits, . _ - and ending .tar.gz (the ending AvP issue #470 gives; the archive is a tar, which keeps the run bit and holds no user id or time)
#   --version         goes into BUILD.txt beside the ref and the commit
#   --install-pinned-packages  installs the compiler and the libraries at their pinned versions with sudo apt-get (what the CI job did first). WITHOUT it nothing is installed, so a developer's machine is never changed
#                     by surprise: the build then uses what is there, and its checks (the compiler's own version string in the program, the list of libraries it asks for) say whether that was the same.
# It is run from anywhere and works in the repository it is in. The build goes in ./build. It stops at the first thing that is wrong, saying what. GITHUB_SHA, GITHUB_REF_NAME, GITHUB_SERVER_URL and
# GITHUB_REPOSITORY are used when they are set (CI), and are worked out from git and the default address otherwise.
set -euo pipefail
usage() { echo "usage: bash tools/make-linux-package.sh [--install-pinned-packages] --pinned-sources <folder> --licences <folder> --out <folder> --name <file name>.tar.gz [--version <version>]" >&2; exit 2; }
refuse() { echo "refused: $1" >&2; exit 2; }
install=0; pinned=""; licences=""; out=""; archive=""; version=""
while [ $# -gt 0 ]; do
	case "$1" in
		--install-pinned-packages) install=1; shift ;;
		--pinned-sources) pinned=${2:-}; shift 2 || usage ;;
		--licences) licences=${2:-}; shift 2 || usage ;;
		--out) out=${2:-}; shift 2 || usage ;;
		--name) archive=${2:-}; shift 2 || usage ;;
		--version) version=${2:-}; shift 2 || usage ;;
		*) usage ;;
	esac
done
[ -n "$pinned" ] && [ -n "$licences" ] && [ -n "$out" ] && [ -n "$archive" ] || usage
[[ "$archive" =~ ^[A-Za-z0-9._-]+\.tar\.gz$ ]] && [[ "$archive" != .* ]] || refuse "--name is letters, digits and . _ - and ends in .tar.gz (the Linux download is a tar): '$archive'"
[ -z "$version" ] || [[ "$version" =~ ^[A-Za-z0-9._+-]{1,64}$ ]] || refuse "--version is letters, digits and . _ + - only"
[ -d "$pinned/downloads" ] && [ -d "$pinned/include" ] || refuse "--pinned-sources $pinned has no downloads/ and include/"
[ -d "$licences" ] || refuse "--licences $licences is not a folder"
# the three folders are made whole paths HERE, from the folder this was started in, and only then does it go to the repository: a relative one named on the command line means what the caller meant
pinned=$(cd "$pinned" && pwd); licences=$(cd "$licences" && pwd)
mkdir -p "$out"; out=$(cd "$out" && pwd)
cd "$(cd "$(dirname "$0")/.." && pwd)"
work=$(mktemp -d "${TMPDIR:-/tmp}/make-linux-package.XXXXXX")
trap 'rm -r -- "$work"' EXIT
sha=${GITHUB_SHA:-$(git rev-parse HEAD)}
ref=${GITHUB_REF_NAME:-$(git rev-parse --abbrev-ref HEAD)}
home_url="${GITHUB_SERVER_URL:-https://github.com}/${GITHUB_REPOSITORY:-Melanikus/AvP}"
step() { echo; echo "== $1"; }

# The compiler is pinned by version, as Open Inteng's Linux release pins it, so the program is made by the same g++ every time (checked in the program itself below). The versions that were installed are
# written in the log and in BUILD.txt.
PACKAGES="libx11-dev=2:1.8.7-1ubuntu0.1
  libgl-dev=1.7.0-1build1
  libasound2-dev=1.2.11-1ubuntu0.6
  g++-13=13.3.0-6ubuntu2~24.04.2
  gcc-13=13.3.0-6ubuntu2~24.04.2
  cpp-13=13.3.0-6ubuntu2~24.04.2
  libgcc-13-dev=13.3.0-6ubuntu2~24.04.2
  libstdc++-13-dev=13.3.0-6ubuntu2~24.04.2"

step "the packages the build needs, each at its pinned version"
if [ "$install" -eq 1 ]; then
	sudo apt-get update
	before="$work/packages-before.txt"
	dpkg-query -W -f='${binary:Package} ${Version}\n' | sort > "$before"
	sudo apt-get install -y --no-install-recommends $PACKAGES
	echo "Every package this step added, with its version (the named ones and what they pulled in):"
	dpkg-query -W -f='${binary:Package} ${Version}\n' | sort | comm -13 "$before" - | tee "$work/packages-installed.txt"
else
	echo "nothing is installed (no --install-pinned-packages): the packages named below are the ones this machine has"
	for p in $PACKAGES; do dpkg-query -W -f='${binary:Package} ${Version}\n' "${p%%=*}"; done | sort | tee "$work/packages-installed.txt"
fi
cmake --version | head -n 1
ninja --version
g++-13 --version | head -n 1

# The run path is $ORIGIN and nothing else: CMAKE_SKIP_BUILD_RPATH drops the build folder's, and the linker flag puts the program's own folder (the $ is quoted so neither ninja nor the shell takes it for a variable).
# -ffile-prefix-map turns this folder into "." in the debug text and in every __FILE__, so no folder of this machine's goes out in the program.
step "configure"
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc-13 -DCMAKE_CXX_COMPILER=g++-13 -DAVP_64BIT=ON \
  -DAVP_DOWNLOADS="$pinned/downloads" -DAVP_THIRD_PARTY_INCLUDE="$pinned/include" \
  -DCMAKE_SKIP_BUILD_RPATH=ON "-DCMAKE_EXE_LINKER_FLAGS=-Wl,-rpath,'\$ORIGIN'" \
  "-DCMAKE_C_FLAGS=-g -ffile-prefix-map=$PWD=." "-DCMAKE_CXX_FLAGS=-g -ffile-prefix-map=$PWD=."

step "build the game"
ninja -C build avp_gl

# The debug text goes to a file of its own, which is not in the package (the program keeps its symbol table, so a crash line can still name its functions). Read back after: the program has its symbol table, no
# debug text, and a link to the debug file's name.
step "keep the debug text apart, and strip it from the program"
debug="$out/avpx-${sha:0:12}.debug"
objcopy --only-keep-debug --compress-debug-sections=zlib build/avp_gl "$debug"
strip --strip-debug build/avp_gl
objcopy --add-gnu-debuglink="$debug" build/avp_gl
readelf -S -W build/avp_gl | grep -q '\.symtab' || { echo "::error::the program has no symbol table"; exit 1; }
! readelf -S -W build/avp_gl | grep -q '\.debug_info' || { echo "::error::the program still has its debug text"; exit 1; }
readelf -x .gnu_debuglink build/avp_gl | grep -q 'avpx-' || { echo "::error::the program has no link to its debug file"; exit 1; }
if readelf -z -W -p .debug_str -p .debug_line_str "$debug" 2>/dev/null | grep -F "$PWD" > /dev/null; then echo "::error::the debug text names a folder of this machine"; exit 1; fi
ls -l build/avp_gl "$debug"

# What the program is: 64-bit, made by the pinned g++, a run path of $ORIGIN alone, and no library but these (libopenal.so.1 is ours, built above; libX11 and libGL are the system's; the rest is the C and C++ runtime).
# A new name here is a library nobody chose: the script stops and says which. The library that ships beside it is read the same way (tools/check-shipped-library.sh).
step "what was built, and what it asks for"
readelf -h build/avp_gl | grep -E "Class|Machine"
readelf -h build/avp_gl | grep -q "Class: *ELF64"
readelf -p .comment build/avp_gl | grep -qF 'GCC: (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0' || { echo "::error::the program was not made by the pinned g++-13 (13.3.0-6ubuntu2~24.04.2)"; exit 1; }
runpath=$(readelf -d build/avp_gl | sed -n 's/.*(\(RUNPATH\|RPATH\)).*\[\(.*\)\]/\2/p')
echo "run path: '$runpath'"
[ "$runpath" = '$ORIGIN' ] || { echo "::error::the program's run path is not \$ORIGIN alone"; exit 1; }
needed=$(readelf -d build/avp_gl | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | LC_ALL=C sort | tr '\n' ' ')
echo "the program asks for: $needed"
allowed="libGL.so.1 libX11.so.6 libc.so.6 libgcc_s.so.1 libm.so.6 libopenal.so.1 libstdc++.so.6 "
[ "$needed" = "$allowed" ] || { echo "::error::the program asks for a library that is not on the list (allowed: $allowed)"; exit 1; }
bash tools/check-shipped-library.sh build/third_party/install/lib/libopenal.so.1 libopenal.so.1 "ld-linux-x86-64.so.2 libc.so.6 libgcc_s.so.1 libm.so.6 libstdc++.so.6"
# the shipped library's own hardening, read from the file by tools/check-elf-hardening.sh --library (position-independent code, full RELRO, a stack that is not executable, the stack protector, fortified calls)
bash tools/check-elf-hardening.sh --library build/third_party/install/lib/libopenal.so.1

# The packer and the checkers have tests of their own: they run first, so a refusal loosened by an edit stops the script before a package is made
step "the packer and the checkers refuse what they must"
bash tools/pack-linux-package-test.sh
bash tools/check-tar-package-test.sh
bash tools/check-shipped-library-test.sh
bash tools/check-elf-hardening-test.sh

# The package: exactly these files, in one folder, as the Windows package lays them out. Nothing in it comes from the clock or the machine: BUILD.txt names the commit and the compiler, never the run, so two runs of one
# commit give the same archive (tools/pack-linux-package.sh).
step "the package, opened again, and what comes out checked"
stage="$work/linux-package"
mkdir -p "$stage/bin" "$stage/shaders" "$stage/licences"
install -m 0755 build/avp_gl "$stage/bin/AvPx"
# the library under its own name (its soname), a regular file: a package holds no link
install -m 0644 "$(readlink -f build/third_party/install/lib/libopenal.so.1)" "$stage/bin/libopenal.so.1"
# the GLSL text, the shader files only (the notes beside them stay out), with its folders, as tools/build-and-package.ps1 copies it
(cd avpx/shaders && find glsl -type f \( -name '*.glsl' -o -name '*.glslh' \) -print0 | xargs -0 -I{} install -D -m 0644 {} "$stage/shaders/{}")
[ -n "$(find "$stage/shaders/glsl" -name '*.glsl' -print -quit)" ] || { echo "::error::no GLSL shader is in the package"; exit 1; }
# our game files: each one checked against its line in package-files/SHA256SUMS.txt before it is copied; a file in the folder without a line stops it
# git keeps the list with plain line ends (LF), and that is what GitHub's Linux runner checks out. A Windows checkout with core.autocrlf on gives it Windows line ends (CRLF), and this script
# run from WSL on such a checkout then read a CR as the last letter of every name, so no listed name was a file's. The CR at the end of each line is taken off once, here, and both readers
# below get the list without it: on the runner there is none to take off, and on a Windows checkout the script now works. No game file's own name holds a CR.
sums=$(tr -d '\r' < package-files/SHA256SUMS.txt)
(cd package-files && printf '%s\n' "$sums" | sha256sum --check --quiet -) || { echo "::error::a game file is not the one package-files/SHA256SUMS.txt lists"; exit 1; }
listed=$(printf '%s\n' "$sums" | sed -n 's/^[0-9a-f]\{64\}  \(.*\)$/\1/p' | LC_ALL=C sort)
[ -n "$listed" ] || { echo "::error::package-files/SHA256SUMS.txt lists no game file"; exit 1; }
present=$(cd package-files && find . -type f ! -path ./README.md ! -path ./SHA256SUMS.txt ! -path ./.gitattributes | sed 's|^\./||' | LC_ALL=C sort)
[ "$listed" = "$present" ] || { echo "::error::package-files holds a file that package-files/SHA256SUMS.txt does not list, or the other way round"; exit 1; }
printf '%s\n' "$listed" | while IFS= read -r name; do install -D -m 0644 "package-files/$name" "$stage/$name"; done
# the pictures are required, as the Windows package requires them: a planet picture and the clouds
[ -n "$(find "$stage/graphics/AvPx/planets" -maxdepth 1 -type f -name '*.dds' -print -quit)" ] || { echo "::error::no planet picture (graphics/AvPx/planets/*.dds) in the package"; exit 1; }
[ -f "$stage/graphics/AvPx/sky/clouds.rim" ] || { echo "::error::no graphics/AvPx/sky/clouds.rim in the package"; exit 1; }
# the licences of what this package holds, from the files the Windows package was made with; ENet's only if the program holds ENet
for name in OpenAL-Soft.txt LGPL-2.1.txt fmt.txt libbinkdec.txt libsmackerdec.txt; do
  [ -s "$licences/$name" ] || { echo "::error::the Windows package's licences have no $name"; exit 1; }
  install -m 0644 "$licences/$name" "$stage/licences/$name"
done
enet=no
# grep reads all of nm's output (no -q): with -q it would stop at the first match, nm would die of SIGPIPE, and under pipefail the test would read false
if nm build/avp_gl | grep ' T enet_host_create$' > /dev/null; then
  enet=yes
  for name in ENet.txt SipHash.txt; do install -m 0644 "$licences/$name" "$stage/licences/$name"; done
fi
[ -d "$licences"/sources/openal-soft ] || { echo "::error::the Windows package's licences have no OpenAL Soft source"; exit 1; }
cp -r "$licences"/sources "$stage/licences/sources"
openal=$(cd "$stage/licences/sources/openal-soft" && ls kcat-openal-soft-*.tar.gz)
here="$home_url"
{
  echo "The libraries this game is built with, and each one's licence. Each file in this folder is that library's own licence, copied from the"
  echo "files the build used. Each line below names a program or library in bin, says what it is and which licences go with it, and, for the"
  echo "ones under the GNU licences, where their source is."
  echo
  if [ "$enet" = yes ]; then
    echo "bin/AvPx: the game, for Linux. Rebellion's and Barry Duncan's terms for it are in License.txt, at the top. Built into it: ENet (licences/ENet.txt, MIT), changed by this project's own patches, which are in its source in vcpkg-overlay-ports/enet, and the reference SipHash that one of them adds (licences/SipHash.txt, CC0). Also built into it, on Linux: libbinkdec and libsmackerdec, Barry Duncan's players for Bink and Smacker films (licences/libbinkdec.txt and licences/libsmackerdec.txt, the GNU Lesser General Public License). Their source, and the source of the whole game at this commit, with CMakeLists.txt to build bin/AvPx again with your own copy of them: $here/tree/$sha."
  else
    echo "bin/AvPx: the game, for Linux. Rebellion's and Barry Duncan's terms for it are in License.txt, at the top. Built into it, on Linux: libbinkdec and libsmackerdec, Barry Duncan's players for Bink and Smacker films (licences/libbinkdec.txt and licences/libsmackerdec.txt, the GNU Lesser General Public License). Their source, and the source of the whole game at this commit, with CMakeLists.txt to build bin/AvPx again with your own copy of them: $here/tree/$sha."
  fi
  echo "bin/libopenal.so.1: OpenAL Soft (licences/OpenAL-Soft.txt: the GNU Library General Public License, version 2, and then the licences of some of its parts), with fmt built into it (licences/fmt.txt, MIT). It may be used under version 2 or any later version, and this project uses it under the GNU Lesser General Public License, version 2.1 (licences/LGPL-2.1.txt). Its source is here with it: upstream's, as the build checked it, in licences/sources/openal-soft/$openal, and this project's own changes to it and the settings it's built with in licences/sources/openal-soft/port, which are also at $here/tree/$sha/vcpkg-overlay-ports/openal-soft. You may put your own build of OpenAL Soft in its place."
} > "$stage/licences/README.txt"
install -m 0644 License.txt PLAYTEST.md "$stage/"
{
  echo "AvPx for Linux, 64-bit (x86_64)."
  echo
  echo "Unpack the tar, then copy what is inside its AvPx folder into your Aliens versus Predator Classic folder (the one that holds avp_rifs),"
  echo "keeping its folders. Start the game from that folder: ./bin/AvPx"
  echo "bin/libopenal.so.1 (OpenAL Soft, built from its pinned source for this package) must stay beside bin/AvPx."
  echo "shaders/glsl/ holds the game's GLSL shaders (text): the game reads them from the folder it is started in."
  echo "The game needs your system's libX11.so.6 and libGL.so.1, and the C and C++ runtime of a current distribution (built on Ubuntu 24.04);"
  echo "they are not in this package."
  echo "BUILD.txt says which commit this is, and SHA256SUMS.txt lists every file with its SHA-256 (sha256sum -c SHA256SUMS.txt checks them)."
} > "$stage/README-LINUX.txt"
{
  echo "$ref $sha${version:+ (version $version)}"
  echo "Linux, 64-bit (x86_64). The compiler: $(g++-13 --version | head -n 1). CMake: $(cmake --version | head -n 1). Ninja: $(ninja --version)."
  echo "The packages installed to build it, with their versions:"
  sed 's/^/  /' "$work/packages-installed.txt"
} > "$stage/BUILD.txt"
chmod 0644 "$stage/README-LINUX.txt" "$stage/BUILD.txt" "$stage/licences/README.txt"
find "$stage" -type d -exec chmod 0755 {} +
# every file but this list, with its hash, as the Windows package's SHA256SUMS.txt; read back at once
(cd "$stage" && find . -type f | sed 's|^\./||' | LC_ALL=C sort | while IFS= read -r f; do sha256sum "$f"; done) > "$work/SHA256SUMS.txt"
install -m 0644 "$work/SHA256SUMS.txt" "$stage/SHA256SUMS.txt"
(cd "$stage" && sha256sum --check --quiet SHA256SUMS.txt) || { echo "::error::a hash in SHA256SUMS.txt is not the hash of the file it names"; exit 1; }
# the guard: the package holds exactly these files at its top and in bin, and nothing outside these folders
top=$(cd "$stage" && find . -maxdepth 1 -type f | sed 's|^\./||' | LC_ALL=C sort | tr '\n' ' ')
[ "$top" = "BUILD.txt License.txt PLAYTEST.md README-LINUX.txt SHA256SUMS.txt " ] || { echo "::error::the package's top files are '$top'"; exit 1; }
bin=$(cd "$stage/bin" && find . -type f | sed 's|^\./||' | LC_ALL=C sort | tr '\n' ' ')
[ "$bin" = "AvPx libopenal.so.1 " ] || { echo "::error::bin holds '$bin', and only AvPx and libopenal.so.1 go there"; exit 1; }
odd=$(cd "$stage" && find . -mindepth 2 -type f | sed 's|^\./||' | grep -v -E '^(bin/(AvPx|libopenal\.so\.1)|shaders/glsl/[A-Za-z0-9._/-]+|licences/[A-Za-z0-9._-]+\.txt|licences/sources/openal-soft/.+|avp_huds/.+|graphics/.+|MelPyth/.+|sound/echo_click\.wav)$' || true)
[ -z "$odd" ] || { echo "::error::the package holds files nobody asked for: $odd"; exit 1; }
bash tools/pack-linux-package.sh "$stage" "$out/$archive" AvPx "$(git log -1 --format=%ct)"
# the archive is opened again the way a release's scan would open it, and what comes out is what went in
# its default of 200 files is close to this package's count (about 175: 79 shaders, 65 game files, the licences and OpenAL Soft's source), so the limit is named here
bash tools/check-tar-package.sh "$out/$archive" "$work/linux-check" --max-files 400
diff -r "$stage" "$work/linux-check/AvPx"
sha256sum "$out/$archive"

# The program's own hardening, read from the file (tools/check-elf-hardening.sh): a position-independent executable, full RELRO, a stack that is not executable, the stack protector and fortified calls. Last, so a
# program without them is named here after the package's own checks have run.
step "the program's hardening"
bash tools/check-elf-hardening.sh build/avp_gl

echo
echo "made: $out/$archive and $out/avpx-${sha:0:12}.debug"
