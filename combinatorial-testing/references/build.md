# Build and distribution

The runtime archive contains `SKILL.md`, `assets/orthogonal/`, the supporting references, `licenses/PICT-MIT.txt`, and two executables per packaged target: `bin/<target>/ct-helper` and `bin/<target>/pict`. The Windows executables use the `.exe` suffix. Run with the binaries for the OS and CPU that execute the skill's shell.

To rebuild, use the separate project source checkout. Its `combinatorial-testing/` directory contains `CMakeLists.txt`, `src/`, and `build/` (including the PICT commit pin, workflow template, and smoke check). These build inputs are not included in the runtime archive. PICT source is fetched separately at the pinned Microsoft commit.

| Target | Build baseline |
| --- | --- |
| `windows-x64` | Visual Studio 2022 x64 with the C/C++ runtime statically linked |
| `macos-arm64` | macOS 11 SDK deployment target, Apple Silicon |
| `macos-x64` | macOS 11 SDK deployment target, Intel |
| `linux-arm64` | Ubuntu 22.04 glibc baseline, Arm64 |
| `linux-x64` | Ubuntu 22.04 glibc baseline, x64 |

The runner smoke checks exercise its own OS image. The macOS deployment setting and Linux build baseline do not establish support for every OS patch version or distribution. The binaries must be executable under the host's software policy. Run on glibc Linux when selecting either Linux binary.

## Build all platforms

In a GitHub repository containing the `combinatorial-testing` directory, place `combinatorial-testing/build/release-workflow.yml` in `.github/workflows/` and run **Package combinatorial testing skill**. The workflow builds on each target, runs an end-to-end smoke check on that runner, and packages one `combinatorial-testing.tar.gz` artifact with the five binary pairs. The tar archive retains the Unix executable bits. Extract it before installing the resulting skill directory. The workflow publishes only CI artifacts.

The network is used during the build to retrieve [Microsoft PICT 3.7.4](https://github.com/microsoft/pict/releases/tag/v3.7.4) at the commit in `build/pict-revision.txt`. The workflow verifies that the checked-out commit and license match the pinned inputs. PICT's [MIT license](https://github.com/microsoft/pict/blob/d529bb1535b725c8f29704f183b23dd344895d02/LICENSE.TXT) must travel with the binaries. Users of the finished skill do not download or install a compiler, Java, R, Python, PICT, or the helper at runtime.

## Build a local platform

At build time you need CMake 3.20 or later, a C++17 compiler, and a checkout of the pinned PICT commit. Use the native CMake configure, build, and install commands in `build/release-workflow.yml`, with the desired platform arguments. Install the helper directly to `bin/<target>`. The upstream PICT install puts its executable in `bin/` under its own prefix; copy that executable into `bin/<target>` alongside the helper. Keep the executable names and their file permissions. The same workflow contains the command for the smoke check.

If the source tree is already available, Apple Clang can also build the macOS executables directly. Use the target architecture (`arm64` or `x86_64`), `-mmacosx-version-min=11.0`, `-std=c++17`, and `-O2`. Compile `src/main.cpp` from the skill for `ct-helper`. From the PICT source directory, compile `api/*.cpp` and `cli/*.cpp` with `-Iapi` for `pict`. This route does not require CMake.
