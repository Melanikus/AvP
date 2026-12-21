# The 64-bit libraries the tests link, built with the address sanitizer, for the sanitizer's own run of every test as 64-bit programs
# (tests/takeouts/sanitize.ps1 -Platform x64). Nothing that ships is built with this. Written 2026-12-21 by Melanikus for the AvP port,
# the 64-bit twin of x86-windows-asan.cmake (read that file's first lines for why the sanitizer needs the libraries built with it too).
#
# Everything else is the game's own 64-bit triplet, read in whole here, so the two can't drift apart. That includes the C runtime as DLLs
# (VCPKG_CRT_LINKAGE dynamic), which the tests use too, with /MD. vcpkg tells one build of a library from another by a hash of the triplet
# file, and a file read in like this isn't part of it. VCPKG_HASH_ADDITIONAL_FILES adds it, so a change to the 64-bit triplet means a new
# build here too, never an old one kept from before.
#
# .github/workflows/tests.yml has fetch-test-libraries build the tests' libraries with this triplet as well, into
# vcpkg_installed/x64-windows-asan, and sanitize.ps1 -Platform x64 links a test against that copy.
include("${CMAKE_CURRENT_LIST_DIR}/x64-windows.cmake")
set(VCPKG_HASH_ADDITIONAL_FILES "${CMAKE_CURRENT_LIST_DIR}/x64-windows.cmake")

# Only the release build. vcpkg's debug flags have /RTC1, the run-time checks, and the compiler refuses them with the sanitizer. The tests
# link the release build anyway.
set(VCPKG_BUILD_TYPE release)

# The sanitizer, on every C and C++ file the library is built from
set(VCPKG_C_FLAGS "/fsanitize=address")
set(VCPKG_CXX_FLAGS "/fsanitize=address")
