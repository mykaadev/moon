# 8. Adding a Third-Party Library

**Guide 8 of 18** · Previous: [7. Adding a Module](07-AddingAModule.md) · Next: [9. Settings and the Console](09-SettingsAndConsole.md) · [All guides](../README.md#guides)

External libraries are declared in one file, `Engine/ThirdParty/ThirdParty.cmake`, each pinned to an exact version and checked against a hash. Modules then refer to them by a short name, like any other [dependency name](../Reference/BuildSystem.md#dependency-names).

You need: a module that will use the library, as in [guide 7](07-AddingAModule.md).

Before you add one, check the [dependency list](../Design/EngineGuide.md#13-dependencies): it says which libraries the engine plans to use, and when. A new library comes in with the work that needs it.

Check its license first. It must be on the allowed list in [Licenses](../Reference/Licenses.md#licenses-that-may-come-in), and so must every part it bundles or pulls in. A small library is usually better written as Moon's own, with the library as a model ([Writing our own from a model](../Reference/Licenses.md#writing-our-own-from-a-model)).

## Step 1: Find a release archive URL

For example a GitHub tag archive:

```text
https://github.com/<owner>/<repo>/archive/refs/tags/v1.2.3.tar.gz
```

## Step 2: Get its hash

```sh
curl -sSL -o library.tar.gz <url>
sha256sum library.tar.gz
```

## Step 3: Declare it in `ThirdParty.cmake`

For a library that ships its own CMake build:

```cmake
FetchContent_Declare(example
    URL https://github.com/owner/example/archive/refs/tags/v1.2.3.tar.gz
    URL_HASH SHA256=<the hash>
)
FetchContent_MakeAvailable(example)
engine_register_dependency(Example example::example)
```

The last line gives the library's CMake target (`example::example`, from its documentation) the short name `Example`.

For a library without a CMake build, download it only and define the library yourself. `ThirdParty.cmake` does this for Dear ImGui and for stb_truetype:

```cmake
FetchContent_Declare(example
    URL ...
    URL_HASH SHA256=...
    SOURCE_SUBDIR docs        # any folder without a CMakeLists.txt
)
FetchContent_MakeAvailable(example)

add_library(ThirdPartyExample STATIC "${example_SOURCE_DIR}/example.cpp")
target_include_directories(ThirdPartyExample SYSTEM PUBLIC "${example_SOURCE_DIR}")
engine_register_dependency(Example ThirdPartyExample)
```

`SYSTEM` keeps the library's own warnings out of your build output.

## Step 4: Keep its license

Copy the library's license text to `Engine/ThirdParty/Licenses/<Library>-LICENSE.txt`, and its `NOTICE` file, if it has one, to `<Library>-NOTICE.txt`. Do the same for each bundled part that has a license of its own. The build puts every text in that folder into the `ThirdPartyNotices.txt` it writes next to each program, so the notices ship with no further step. A library used only by tests goes in `Licenses/Tests/` instead, which is not shipped.

## Step 5: Use it from a module

```cmake
engine_module(MyModule
    PRIVATE_DEPS  Example
)
```

## Guidelines

- Prefer `PRIVATE_DEPS` and keep the library's types out of your module's public headers ([public or private dependency?](07-AddingAModule.md#public-or-private-dependency)). If gameplay code needs the functionality, wrap it in an engine type, as the renderer wraps stb_truetype in `MFont`.
- Configure libraries without exceptions where they support it; engine code does not use exceptions.
- To upgrade, change the URL and hash, then build with `--clean`. Check whether the license changed, and copy the new text if it did.

## Next

[9. Settings and the Console](09-SettingsAndConsole.md): change settings while the game runs, and add settings and console commands of your own.
