# How we write code here

This file is for anyone who changes this code, now or decades from now, person or program. The game is from 1999, and much of
how it worked lived in its authors' heads. We want the next person to find everything they need in the repository itself.

**Every rule here says why it exists and what enforces it.** A rule a machine checks is listed with that check. A rule only a
reviewer can check says so plainly, because a rule nothing enforces gets forgotten. **When you add a rule,** give it the next
number, a plain reason and what enforces it, in the same pull request as the change that taught us the rule.

This is the start of the standard. More rules come as we find them, and the whole tree gets one mechanical formatting pass
later, after the hardening work.

## The rules

### 1. Put `const` first for an enum type, and for a type from inside a template; ask without `std::void_t`

**Why:** Snyk Code, one of the scanners every change has to pass, can't read a declaration that has the word `enum` and then a
`const` after the type's name. The compiler accepts it, so nothing else would tell you: the scanner just skips the whole file, and
a file it skips is a file nobody checked for security holes.

In C++ the word `enum` isn't needed in front of an enum's name, and `const` reads naturally first, so the plain way is also the
shorter one:

```cpp
const WEAPON_SLOT last = static_cast<WEAPON_SLOT>(MAX_NO_OF_WEAPON_SLOTS - 1);   // yes
enum WEAPON_SLOT const last = (enum WEAPON_SLOT)(MAX_NO_OF_WEAPON_SLOTS - 1);   // no: Snyk Code can't read this file
```

The cast `(enum WEAPON_SLOT)-1` and `static AvP_GameStats const zero = {};` were tested too, and Snyk Code reads both. Only the
declaration form is the problem.

**How we found it:** in November 2026 one test file couldn't be read. Running the scan on copies with parts left out narrowed
it down to one file, then one part of it, then this one form.

**The second form,** found the same month: a type named from inside a template, written with the template's `<...>` in front
of it, such as a map's `std::map<...>::iterator` or `::const_iterator`, with `const` after it. Snyk Code skips a file with that too.
(A name like `std::string::size_type`, with no `<...>` written, is read fine.) Write `const` first, or leave it out:

```cpp
const auto found = pictures.find(name);                                              // yes
std::map<std::string, Picture>::const_iterator found = pictures.find(name);          // yes
std::map<std::string, Picture>::const_iterator const found = pictures.find(name);    // no: Snyk Code can't read this file
```

**How we know:** pull request #56 failed its scan with 650 of 651 C and C++ files read. The one change after that was a single
line in `tests/net_start_test.cpp`, `std::map<...>::iterator const held = ...` written as `const auto held = ...`, and the next scan
read all 651 (commit `8a382e01`). #58 had hit the same form earlier (`custom_maps_test`, commit `642e0ae4`), but that fix changed
two other forms at the same time, so it only agrees with this.

**The third form,** found in December 2026: a class template partially specialised on `std::void_t<...>`, deriving from
`std::true_type`. It's the usual way to ask the compiler whether some code can be written, and Snyk Code skips a file with it.
Ask with two overloaded functions instead. The first exists only when the code can be written, and answers yes. The second takes
anything, and answers no. A call with `0` picks the first whenever it exists, because `0` is an `int`, and an `int` is a closer
match than "anything":

```cpp
template <typename T>                                                   // yes
static auto BracesTakeANumberAsked(int) -> decltype(T{ 0 }, true) { return true; }
template <typename T>
static bool BracesTakeANumberAsked(...) { return false; }
// and then BracesTakeANumberAsked<T>(0)

template <typename T, typename = void>                                  // no: Snyk Code can't read this file
struct BracesTakeANumber : std::false_type {};
template <typename T>
struct BracesTakeANumber<T, std::void_t<decltype(T{ 0 })>> : std::true_type {};
```

**How we know:** two scans each read all but one C and C++ file: 1114 of 1115 with `tests/object_type_test.cpp` written the
"no" way (commit `fcbb53ab`), and 1115 of 1116 with `tests/switch_light_enums_test.cpp` (commit `d489f943`). Each time the file
not read was a `.cpp`, and the test was the one `.cpp` its branch had changed. The next commit on each (`f48b96f8` and `c147bb0c`)
took out the specialisation and its `std::true_type` and `std::false_type`, changed nothing else, and both scans read every file.
`alignof` and `std::underlying_type`, new in the same tests, stayed, so Snyk Code reads those. It isn't known which part of the
form it can't read, the specialisation on `std::void_t` or deriving from `std::true_type`, so write neither.

**What doesn't need it:** `const` after a plain type, a pointer or a template itself is read fine, and the repository is full of
it: hundreds of lines such as `size_t const nBytesAsked`, `char *const keyName`, `std::vector<int> const numbers` and
`std::string::size_type const tests`.
Only the three forms above are known to stop the scan, so the rule is only about them.

**What enforces it:** two checks, and a pull request has to pass both.

- The step "Refuse the forms Snyk Code can't read (CODING-STANDARD.md, rule 1)", in the job "Release checks on Ubuntu" in
  `.github/workflows/tests.yml`. It reads every C and C++ file in the repository, line by line, and names each line written
  any of these ways, with its file and line number. For the third form it looks for `void_t` then `<`, the one part of that form
  it can't do without, so any use of `std::void_t` is refused. It also looks for `true_type` and `false_type` as whole words,
  for the form's other part: it isn't known which of the two Snyk Code can't read, so both are refused until a test shows
  which. It reads lines, not code, so a comment written this way is refused too (say it another way), and a declaration
  split over two lines isn't seen.
- The step "Fail if Snyk Code skipped any C/C++ file" in `.github/workflows/snyk.yml`. It counts the C and C++ files in the
  repository and the files Snyk Code read, and fails if they differ. It catches a file the first check misses, and anything
  else Snyk Code can't read, but it doesn't say which file it was.
### 2. No function of ours is declared or defined with the name of a Windows file call

**The names:** `CreateFile`, `ReadFile`, `WriteFile`, `DeleteFile`, `CopyFile` and `MoveFile`, with or without the ending `A`, `W`,
`Ex`, `ExA`, `ExW` or `2`.

**Why:** Snyk Code, the other scanner every change has to pass, joins functions by their names across the whole repository. A
function of ours called `ReadFile` is read as the very function the game's code calls when it calls Windows' `ReadFile`, so every
Windows call of that name is read as a call of ours, and what the scan finds follows from that. Nothing is wrong with the function;
the name is what makes the scan read the program wrongly.

**What to do instead:** give the function a name of its own that is used nowhere else, such as `ReadTestBytes` for a test's helper
that reads a file. Where the Windows name has to exist because the game calls it, as in the Linux build, the function is declared
and defined under another name, `PosixShim_ReadFile` and so on, in `avpx/platform/linux/include/windows.h` and `avpx/platform/linux/os_compat_posix.cpp`, and
`avpx/platform/linux/include/windows.h` maps the Windows name onto it with one `#define`, as Windows' own headers map `CreateFile` to
`CreateFileW`. The game's calls keep the Windows names, and a call is not a definition, so nothing is refused. That header is the
only place those names are mapped.

**How we found it:** on 2026-12-12 six test helpers named like Windows file calls were renamed, and the check below was written.
On 2026-12-18 it was run on the Linux build and found the nine file-call shims there named exactly like the Windows calls (18
lines in `avpx/platform/linux/`) and two more test helpers; all were renamed the same way.

**What enforces it:** the step "Refuse a function of ours named like a Windows file call" in the job "Release checks on Ubuntu" in
`.github/workflows/tests.yml`. It reads every C and C++ file in the repository, line by line, and names each line that defines or
declares a function with one of those names, with its file and line number. A call is not refused. It reads lines, not code, so a
definition split over two lines is seen only by its first line.
