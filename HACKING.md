# Development HOWTO

This document describes the development process we're following. It's required reading for anyone intending to contribute.


## Dependencies

The build needs CMake, Ninja and one of these compilers:
* MSVC 14.52+ (Visual Studio 2026 18.12+).
* GCC 15+, with lld or mold as the linker.
* AppleClang 17+ (Xcode 26.0.1+).

By default, we are using prebuilt dependencies, and they are resolved automatically during the cmake phase.

The checks, packaging and the Android build need more tools. Where CI pins a version, it is the one given here:
* Python, for the style checks and the `*_Parallel` test targets.
* lua-language-server 3.19.2, for the Lua style check.
* clang-tidy 23.1.6, for `check_tidy`.
* glslangValidator, `glslang-tools` on Ubuntu, for the shader check.
* doxygen 1.18.0, for the documentation check.
* actionlint 1.7.12 and shellcheck, for the workflow check.
* dmgbuild 2.0.0, for the macOS `OpenEnroth_Package` target.
* Android SDK with NDK 28.1.13356709, JDK 17 and `make`, for the Android build. The armeabi-v7a and x86 targets also need a 32-bit C compiler for luajit's buildvm: `gcc-multilib` on x86-64 Linux, `gcc-i686-linux-gnu` and `libc6-dev-i386-cross` on arm64 Linux. On an arm64 Linux host the NDK runs under x86-64 emulation and needs the amd64 `libc6` and `zlib1g`, and buildvm runs under i386 emulation.


## Building on \*nix platforms

This project uses the [CMake](https://cmake.org) build system. On Ubuntu, first install Ninja, the linker and the OpenGL development files:

```
$ sudo apt install ninja-build lld libglu1-mesa-dev
```

Then use the following commands to clone the repository and build OpenEnroth:

```
$ git clone --recurse-submodules --shallow-submodules https://github.com/OpenEnroth/OpenEnroth.git
$ cd OpenEnroth
$ cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
$ cd build
$ ninja
```

To build for 32-bit x86 on Ubuntu, run these from the root of the cloned repository instead:

```
$ sudo dpkg --add-architecture i386
$ sudo apt update
$ sudo apt install ninja-build lld gcc-multilib g++-multilib libglu1-mesa-dev:i386 libc6-dev:i386
$ cmake -B build-x86 -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_FLAGS=-m32 -DCMAKE_CXX_FLAGS=-m32 -DCMAKE_ASM_FLAGS=-m32
$ cd build-x86
$ ninja
```

You can also select platform dependent [generator](https://cmake.org/cmake/help/latest/manual/cmake-generators.7.html) for your favorite IDE.


## Building on MacOS

Everything written above for \*nix platforms applies.

Make sure you have Xcode 26.0.1+ installed. Do this through the App Store or by downloading it from the [Apple Developer website](https://developer.apple.com/download/more/).

Install CMake and Ninja, e.g. with `brew install cmake ninja`.


## Building on Windows

* Get [git](https://git-scm.com/download/win) and [Visual Studio 2026 18.12+](https://visualstudio.microsoft.com/downloads/). Note that you will need the MSVC compiler, so while you can use Visual Studio Code, you will still need to download the plain old Visual Studio.
* Clone, fork or download the repo `https://github.com/OpenEnroth/OpenEnroth`.
* Open the folder in Visual Studio.
* Select build configuration (x32 or x64) and wait for CMake configuration to complete.
* Select startup item as `OpenEnroth.exe`.
* Run!

To build from the command line instead, open the x64 Native Tools Command Prompt for Visual Studio, or the x86 one for a 32-bit build. Make sure `cmake` and `ninja` are on PATH, then run the commands from the \*nix section. This is how CI builds Windows.

If you wish you can also disable prebuilt dependencies by turning off `OE_USE_PREBUILT_DEPENDENCIES` cmake option and pass your own dependencies source, e.g. via [vcpkg](https://github.com/microsoft/vcpkg) integration.

__Be aware__ that switching branches doesn't update git submodules. After checking out a different branch, run `git submodule update --init`.


## Coding style

For the C++ code we are following the [Google C++ Style Guide](http://google.github.io/styleguide/cppguide.html). Source code is automatically checked against it and pull request will fail if you don't follow it.

To perform a style check before pushing anything you can build `check_style` target, e.g. with `ninja check_style` in the build directory. In Visual Studio you can do that by going to ***Solution Explorer → Change Views → CMake targets***. Right click and build `check_style`, errors will be listed in output.

CI also runs `clang-tidy` with the checks listed in `.clang-tidy`, and any finding fails the build. To run it locally you need the clang-tidy version listed above, with its `run-clang-tidy.py` alongside it on PATH, ahead of any distro LLVM. Distro packages are usually older than that. The PyPI `clang-tidy` package has both and is the one CI installs. Install it with pipx or into a virtualenv, not into the system python. Reconfigure so that cmake finds it, then build the `check_tidy` target. Only the ninja and makefile generators offer that target, because they are the ones that write a compile commands database.

The workflows in `.github/workflows` are checked in CI with actionlint, which runs shellcheck over their scripts when shellcheck is on PATH. Run `actionlint` from the repository root to check them locally.

We also follow some additional style preferences, as listed below.

Documentation:
* Documentation should be in doxydoc format with `@` used for tags, and starting with `/**` comment introducer. Use `@param[out]` for output parameters.
* Documentation should be written in English.
* Please leave original function offsets intact. If you have a chance, move them to doxygen comments using `@offset` doxygen tag (e.g. `@offset 0xCAFEBEEF`).

Naming:
* Use `MM_` prefix for macro naming. Macro names should be in `SNAKE_CASE_ALL_CAPS`.
* Use `SNAKE_CASE_ALL_CAPS` for `enum` values. E.g. `ITEM_CRATE_OF_ARROWHEADS`, `ITEM_SLOT_RING6`.
* For naming enum values, prefix the name with the name of the type, e.g. `MONSTER_TROLL_A` for a value of `enum class MonsterId`. For values that are then used in array bounds, put the `_FIRST`, `_LAST` and `_COUNT` right after the name of the type, e.g. `ITEM_FIRST_MESSAGE_SCROLL`.
* Use `CamelCase` for everything else.
* Type names should start with a capital letter. E.g. `IndexedArray`, `InputAction`, `LogLevel`. This applies to all types, including classes, structs, enums and typedefs, with certain exceptions as listed below.
* Method & function names should start with a lowercase letter. E.g. `Vec3::length`, `gridCellToWorldPosX`, `ceilingHeight`.
* Getters are named after what they return, without a `get` prefix. Setters do use a `set` prefix. So it's `damage()` and `setDamage()`, and not `getDamage()` and `setDamage()`.
* Variable names should start with a lowercase letter. E.g. `int monsterCount = level->monsterCount()`.
* Names of private members should start with an underscore to visually distinguish them from variables without having to spell out `this->` every single time. E.g. `_initialized = true`, where `_initialized` is a member field.
* Note that the above doesn't apply to POD-like types as for such types all members are public and are named just like ordinary variables.
* Exceptions to the rules above are STL-compatible interfaces, which should follow STL naming rules. So it's `value_type` for iterator value type, and `push_back` for a method that's adding an element to a container.

Code formatting:
* Lines are at most 200 columns, `check_style` enforces it. Prefer ~120, but readability wins over the number: a long line is fine, ugly wrapping isn't. Applies to all file types, not just C++. Don't wrap at 80!
* Comments stay within 120 columns, the 200 limit is for code. The exception is a trailing comment, it's part of the code line it's on and only needs to fit in 200 together with it.
* A trailing comment is separated from the code by a single space, e.g. `int x = 0; // Comment.`, and not by the two spaces the Google style guide and PEP 8 ask for. Applies to all file types, not just C++. When trailing comments on neighboring lines are aligned into a column, the column sits one space after the longest line it runs past, whether that line has a comment or not.
* An `if`, a `for` or a `while` doesn't need braces when its body is a single statement that carries no braces itself. This applies recursively, so a brace at any depth forces braces all the way up. A braced initializer or a lambda body doesn't count when it's on a single line. The innermost statement has to fit on one line as well, so a call wrapped over several lines gets braces.
* An `if` with an `else` braces all of its bodies. A lone `if` doesn't have to. When an `else` holds nothing but an `if`, write `} else if (...) {`.
* A `do`/`while`, a `switch` and a `try`/`catch` always brace their bodies.
* Header files start with `#pragma once`. Don't use the `#ifndef` guards that the Google style guide and the `check_style` message ask for.
* `*` and `&` in type declarations should be preceded by a space. So it's `char *string`, and not `char* string`.
* Sort method definitions in `.cpp` files in the same order as they appear in the `.h` file.
* In header files, use an additional `private:` label before listing all class fields at the end of the class declaration.
* Use `virtual` prefix for all virtual functions, even when `override` is also present.
* When an `#else` or `#endif` is far enough from its `#if` that the two don't fit on screen together, repeat the condition there verbatim, e.g. `#endif // _WINDOWS`. In an `#elif` chain, repeat the condition of the last `#elif`.
* Indent after the `#` inside a conditional, e.g. `#   define MM_FOO 1`, when the block is compact enough to read as preprocessor logic. A conditional wrapping ordinary code is left at column zero.

Language features:
* We use C++23. Prefer modern alternatives where appropriate, e.g. `contains()` instead of `find() != end()`.
* Use `using Alias = Type` instead of `typedef Type Alias`.
* Use `enum class`es followed by `using enum` statements instead of ordinary `enum`s. This provides type safety without changing the syntax. For flags, use `Flags` class.
* It's OK to use plain `enum`s if you really need to have implicit casts to integer types, but this is a very rare use case. If you're using `enum` values to index into some array, consider using `enum class` coupled with `IndexedArray`.
* Make your code speak for itself when it comes to ownership. If a function takes ownership of one of its parameters, it should take `std::unique_ptr` by value. If it allocates its result and passes ownership to the caller, then it should return `std::unique_ptr`.
* Use an `int` unless you need something else. Don’t try to avoid negative values by using `unsigned`, this implies many changes to the usual behavior of integers and can be a source of bugs. See a section in [core guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#arithmetic) for more info. However, don't overdo it, use `size_t` for indexing into STL containers.
* For string function parameters, use `std::string_view` passed by value. 
  * In general, you shouldn't bother optimizing code paths where you might save an allocation by moving in an `std::string` or passing it by const reference, the performance benefits are almost always negligible.
  * Use `TransparentString*` classes if you need to index into a string map using `std::string_view` keys.
  * However, feel free to use `std::string` or `const std::string &` parameters where it makes your code simpler (e.g. by avoiding jumping through hoops if you'll need to create an intermediate `std::string` object anyway).
  * C++ is notoriously bad when it comes to string concatenation (you can't concatenate `std::string_view` with a string literal using `operator+`, and never will). In most cases you should be fine just using `fmt::format` for this. If `fmt::format` looks like an overkill, use `join` from `Utility/String/Join.h`.
* We generally refrain from using namespaces because OpenEnroth is a relatively small codebase, and we don't need the measures advocated by the Google style guide to prevent name clashes.
  * We don't put user-facing classes into namespaces because it ultimately leads to code where you have `ns1::Context` and `ns2::Context`, and when coupled with a bit of `using` here and there this makes the code harder to read and reason about. Please spend some time coming up with good names for your classes instead.
  * We sometimes use namespaces to group related functions, e.g. see `namespace lod`.
  * Exception is `namespace detail` that you're encouraged to use to hide implementation details and to prevent cluttering of the global namespace.
  * Use `static` for functions and variables that are private to a `.cpp` file, and not an anonymous namespace. This is the opposite of what the Google style guide advises, but it reads better, and it's what the codebase does.
* `std::string`s in the code are assumed to be UTF8-encoded as advised by [utf8everywhere](https://utf8everywhere.org/). On Windows this is ensured by the `UnicodeCrt` class that sets up the standard library to use UTF8 encoding. Thus, you don't need to bother with `std::u8string`, and you can safely convert `std::filesystem::path` to string by calling `path.string()`.
  * This is not yet true for in-game strings. E.g. strings for the Russian localization are in CP1251.

Error handling:
* Use `assert`s to check for coding errors and conditions that must never be false, no matter how the program is run.
* Use exceptions for non-recoverable errors. It's usually OK to just throw an instance of `class Exception`.
* Use `Logger` for warnings and recoverable errors.
* We don't yet have a mechanism for displaying errors to the user through the UI. This document will be updated once this is implemented.

There is a lot of code in the project that doesn't follow these conventions. Please feel free to fix it, preferably not mixing up style and logical changes in the same PR.


## Code Organization

OpenEnroth code is broken up as follows:
* `thirdparty` – this is where all external libraries go.
* `Utility` – generic utility classes and functions go here. Utility classes should be domain-independent (e.g. should make sense in a context of some other project) and should depend only on `thirdparty` libraries.
* `Library` – collection of independent libraries that the engine is built on top of. Code here can depend on `Utility` and other libraries in `Library`. However, there should be no cyclical dependencies between libraries here.
* `Library/Platform` is our platform abstraction layer on top of SDL.
* `Core` – collection of libraries that are specific to OpenEnroth, including parts of the engine itself. The difference from `Library` is that code here makes little sense in the context of another project. Code here can depend on `Utility` and `Library`, and as in `Library` there should be no cyclical dependencies.
* The rest of the code is currently pretty tangled with each part depending on each other. This document will be updated once we have some progress there.

Our basic guidelines for code organization are:
* One `CMakeLists.txt` file per folder. Exceptions are /android, /CMakeModules and /resources.
* One class per source file, with the name of the source file matching the name of the class. Exceptions are small structs, which are usually easier to pack into a single source file, and helper classes, which generally should stay next to the main class. Note that this guideline doesn't apply to source files that mainly declare functions.
* Include a header from another folder by its full path from `src`, as in `#include "Engine/Graphics/Indoor.h"`. Only headers in the same folder are included by bare name, and `..` never appears in an include path. Folder-relative paths hide dependency edges from every tool that reads the include graph, so a package can look decoupled while it isn't.


## Testing

We strive for a good test coverage of the project, and while we're not there yet, the current policy is to add tests for all the bugs we fix, as long as the fix is testable. E.g. graphical glitches are generally very hard to test, but we have the infrastructure to test game logic and small isolated classes.

Tests in OpenEnroth fall into four categories:
* Unit tests. These are a standard breed of tests, written using Google Test. You can see some examples in `src/Utility/Streams/Tests`.
* Game tests. If you're familiar with how testing is done these days for complex mobile apps, then you can consider game tests a variation of UI tests that's specific to our project. Game tests need game assets to run.
* Retrace tests. These play back every trace in `test/Data/`, record it anew and check that the result matches the stored trace, so that traces stay in canonical form. A failing one is fixed with `OpenEnroth retrace`, see below. They need game assets to run.
* Integration tests. These run the `OpenEnroth` binary as a separate process, which lets them cover the startup sequence. They need game assets to run.

Game tests work by instrumenting the engine, and then running test code in between the game frames. This code usually sends events to the engine (e.g. mouse clicks), which are then processed by the engine in the next frame, but it can do pretty much anything else – all of engine's data is accessible and writable from inside the game test.

As typing out all the events to send inside the test code can be pretty tedious, we also have an event recording functionality, so that the test creation workflow usually looks as follows:
* Fix the bug.
* Load a save that used to reproduce the bug that you've just fixed.
* Press `Ctrl+Shift+R` to start recording an event trace. Check logs to make sure that trace recording has started.
* Perform the steps that used to reproduce the bug.
* Press `Ctrl+Shift+R` again to stop trace recording. You will get two files generated in the current folder – `trace00001.json` and `trace00001.mm7`, with
the number one past the highest existing one, so the freshest trace always sorts last.
* Rename them into something more suiting (e.g. `issue_XXX.json` and `issue_XXX.mm7`) and place them into `test/Data/`.
* Create a new test case in one of the game test files in [the game tests folder](https://github.com/OpenEnroth/OpenEnroth/tree/master/test/Bin/GameTest).
* Use `TestController::playTraceFromTestData` to play back your trace, and add the necessary checks around it.

If you need to record a trace with non-standard FPS (e.g. if an issue doesn't reproduce on lower FPS values), set `debug.trace_frame_time_ms` config value before starting OpenEnroth for recording.

To run all unit tests locally, build a `OpenEnroth_UnitTest` cmake target and run `<build-dir>/test/Bin/UnitTest/OpenEnroth_UnitTest`.

To run all game tests locally, set `OPENENROTH_MM7_PATH` environment variable to point to the location of the game assets, then build `Run_GameTest_Headless_Parallel` cmake target. Alternatively, you can build `OpenEnroth_GameTest`, and run it manually, passing the paths to both game assets and the test data via command line. Run `OpenEnroth_GameTest --help` for a list of options. Note that you can pass `--headless` to run tests in headless mode. Test data is located in `test/Data/`.

To run all retrace tests locally, set `OPENENROTH_MM7_PATH` as above and build `Run_RetraceTest_Headless_Parallel`.

To run all integration tests locally, set `OPENENROTH_MM7_PATH` as above and build `Run_IntegrationTest`. Alternatively, build `OpenEnroth_IntegrationTest` and run it manually with `OPENENROTH_MM7_PATH` set, passing the path to the `OpenEnroth` binary via `--binary-path`.

If you need to look closely at the recorded trace, you can play it by running `OpenEnroth play --speed 0.5 <path-to-trace.json>`. Alternatively, if you already have a unit test that runs the recorded trace, you can run `OpenEnroth_GameTest --speed 0.5 --gtest_filter=<test-suite-name>.<test-name> --test-path <path-to-test-data-folder>`. Note that `--gtest_filter` needs that `=` and won't work if you try passing the test name after a space. 


## How to deal with `Random state desynchronized`

Changing game logic might result in failures in game tests because they check the random number generator state after each frame, and this will show as `Random state desynchronized when playing back trace` message in test logs. This is intentional – we don't want accidental game logic changes. **If** the change was actually intentional, then you will need to either retrace or re-record the failing traces:
* To retrace, run `OpenEnroth retrace <path-to-trace.json>`. Note that you can pass multiple trace paths to this command. Use paths into `test/Data/` directly.
* Commit the updated traces alongside your code changes in the same PR.


## Scripting

We're using Lua as the scripting language, and all our scripts are currently located under the `resources/scripts` folder.


#### Lua Language Server
Script files undergo a syntax checking process during the build generation. If you intend to work with scripts, it is recommended to install the [Lua Language Server](https://github.com/LuaLS/lua-language-server) to run the style checker locally. Follow these steps to setup `LuaLS` locally:
- Install `LuaLS` at the version listed under Dependencies, through one of the [following methods](https://luals.github.io/#other-install). Ensure that the lua-language-server executable is available in the `PATH` environment variable.
- Generate the project.
- The `check_style` target is now including scripting in its tests.

Little note: If `LuaLS` is not found, everything still build but no checks will be run against the Lua scripts. This is worth checking before you push, as CI does run them. The devcontainer ships `LuaLS` already, so there's nothing to install there.

#### Tools
If you edit scripts in [VS Code](https://code.visualstudio.com/) with the [LuaLS extension](https://luals.github.io/#vscode-install), open the root repository folder, so that `LuaLS` reads the project's configuration file.

#### Event scripts
Map events can be written in Lua against the `evt` API of [MMExtension](https://github.com/GrayFace/MMExtension). `resources/scripts/maps/<map>.lua` and `resources/scripts/maps/*.<map>.lua` are loaded with their map, and the scripts in `resources/scripts/global/` are loaded when a game is started or loaded. This is where fixes for bugs in the shipped evt files go, see `resources/scripts/maps/d27.lua`. The API itself is in `resources/scripts/mmext/core.lua`. A script sees only this API and the Lua functions listed there, and every script has its own globals. It can't reach files, other programs, raw memory or the game's other Lua modules.

A new script has to be listed in `RESOURCE_SOURCES` in `resources/CMakeLists.txt`.

#### Modding ?
Scripting is used for debugging and for the event scripts above. Modding support is not planned for the near future. You can check the [milestones](https://github.com/OpenEnroth/OpenEnroth/milestones) to get a better idea.


## Console Commands

The game features a console capable of executing various Lua script commands. To activate this feature, please follow these steps:

1. Launch the game.
2. Begin by loading an existing game or creating a new one.
3. Once in-game, press the `~` key to open the debug console.

Currently, the console is only available while in-game.


## Additional Resources

Old event decompiler and IDB files can be found [here](https://www.dropbox.com/sh/if4u3lphn633oit/AADUYMxNcrkAU6epJ50RskyXa?dl=0). Feel free to ping `zipi6616` on Discord for more info.

An archived snapshot of the codebase from before the first commit in this repository is kept at [OpenEnroth_PreHistory](https://github.com/OpenEnroth/OpenEnroth_PreHistory). That tree is still flat and carries the unsorted `mm7_*.cpp` decompilation dumps, so it's mostly useful for tracing where a piece of code originally came from.


## Support

Still having problems? Ask for help on our discord! [![](https://img.shields.io/badge/chat-on%20discord-green.svg)](https://discord.gg/jRCyPtq)
