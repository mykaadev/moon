# Adding a Third-Party Library

External libraries are declared in one file, `Engine/ThirdParty/ThirdParty.cmake`, each pinned to an exact version and checked against a hash. Modules then refer to them by a short name.

## Steps

1. **Find a release archive URL**, for example a GitHub tag archive:
   `https://github.com/<owner>/<repo>/archive/refs/tags/v1.2.3.tar.gz`

2. **Get its hash**:

   ```sh
   curl -sSL -o library.tar.gz <url>
   sha256sum library.tar.gz
   ```

3. **Declare it** in `ThirdParty.cmake`. For a library that ships its own CMake build:

   ```cmake
   FetchContent_Declare(stb_example
       URL https://github.com/owner/example/archive/refs/tags/v1.2.3.tar.gz
       URL_HASH SHA256=<the hash>
   )
   FetchContent_MakeAvailable(stb_example)
   engine_register_dependency(Example example::example)
   ```

   The last line gives the library's CMake target (`example::example`, from its documentation) the short name `Example`.

   For a library without a CMake build, download it only and define the library yourself, as `ThirdParty.cmake` does for Dear ImGui:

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

4. **Use it** from a module:

   ```cmake
   engine_module(MyModule
       PRIVATE_DEPS  Example
   )
   ```

## Guidelines

- Prefer `PRIVATE_DEPS` and keep the library's types out of your module's public headers. If gameplay code needs the functionality, wrap it in an engine type.
- Configure libraries without exceptions where they support it; engine code does not use exceptions.
- To upgrade, change the URL and hash, then build with `--clean`.
