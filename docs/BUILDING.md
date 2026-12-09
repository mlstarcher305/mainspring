# Building Mainspring from source

You only need this to change the code yourself; the [Mac build from CI](RUNNING-ON-MAC.md) is the easy way to
run it. If you come from web development: CMake plays the role of `package.json` scripts plus a bundler config,
CMake's FetchContent is like `npm install` with pinned versions, and `ctest` is `npm test`.

## One-time setup on a Mac

```sh
xcode-select --install          # Apple's compilers (a few minutes)
brew install cmake ninja        # build tools (needs Homebrew: https://brew.sh)
git clone https://github.com/mlstarcher305/mainspring.git
cd mainspring
```

## Build, test and run

```sh
cmake -S . -B build -G Ninja                  # configure: downloads JUCE, Faust and test libraries
cmake --build build                           # compile (the first time takes 10 to 20 minutes)
ctest --test-dir build --output-on-failure    # run every automated test
open build/app/MainspringApp_artefacts/Release/Mainspring.app
```

Later builds only recompile what changed and take seconds to a minute.

Useful options, passed to the first command as `-DNAME=VALUE`:

| Option | Default | What it does |
| --- | --- | --- |
| `MAINSPRING_BUILD_APP` | `ON` | Build the desktop app and test plugins. `OFF` builds only the engine and its tests, in about a minute. |
| `MAINSPRING_WITH_FAUST` | `ON` | Build live-coded Faust support. Builds libfaust from source (a few minutes, once). |
| `MAINSPRING_FAUST_SOURCE_DIR` | empty | A Faust checkout with `build/lib/libfaust.a` already built, to skip that step. |
| `CMAKE_OSX_ARCHITECTURES` | your Mac's | Set to `"arm64;x86_64"` for a build that runs on Apple Silicon and Intel. |

## Rendering scenes without the app

```sh
./build/tools/mainspring-render tests/scenes/two-clocks.json two-clocks.wav
./build/tools/mainspring-render tests/scenes/link-and-follow.json out.wav --solo B-click
```

Scene files are described in [scene-format.md](scene-format.md).

## When a reference render changes on purpose

The render tests compare each scene with `tests/references/<scene>.wav`. If you change the engine's sound
deliberately, regenerate them, listen to the new files, and commit them:

```sh
MAINSPRING_UPDATE_REFERENCES=1 ctest --test-dir build -R engine.render
```
