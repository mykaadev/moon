# The window and the system

<!-- route {"id": "system", "family": "start"} -->

*From one thin layer over the operating system to a service of your own.*

The code of a game never talks to Windows. It asks a few small classes for a window, a file, a program or a thread, and only their `.cpp` files know the system. This page follows the program through that layer, also to the moment when something breaks.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartPlatform](02-Startup.md#startplatform)

<!-- stop {"id": "platform"} -->

## Making the window

<!-- stop {"id": "system-window", "file": "Engine/Source/Engine/Platform/Private/Platform/Objects/MWindow.cpp", "from": "TResult<TUniquePtr<MWindow>> MWindow::Create(", "to": null, "mark": ["Desc.bOffscreen", "SDL_Init", "OpenCount", "SDL_CreateWindow", "MakeError"], "checked": "6a2b2fabf3a3"} -->

The library SDL opens the window and knows the differences between the systems. The class around it keeps SDL out of the rest: its header only names a few types of SDL. The first window starts the library, and the destructor of the last one stops it. If something fails, the caller gets a text and no window. With `bOffscreen`, the same code works without a screen, as in tests.

[`Engine/Source/Engine/Platform/Private/Platform/Objects/MWindow.cpp`](../../Source/Engine/Platform/Private/Platform/Objects/MWindow.cpp)

## [The worker threads](16-BackgroundLoading.md#the-worker-threads)

<!-- stop {"id": "jobs"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [Reading the events](09-OneFrame.md#reading-the-events)

<!-- stop {"id": "poll-events"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## [Files that change](16-BackgroundLoading.md#files-that-change)

<!-- stop {"id": "poll"} -->

## Watching a folder

<!-- stop {"id": "system-watch", "file": "Engine/Source/Engine/Core/Private/Core/FileSystem/Objects/MFileWatcher.cpp", "from": "TArray<FFileChange> MFileWatcher::Poll()", "to": null, "mark": ["ReadEvents(Changes)", "ReadFolderEvents(Changes)", "CompareStamps(Changes)", "Each.Path.IsEmpty()"], "checked": "73e47d0df903"} -->

Here three ways lead to one answer. Linux tells about each change through a handle, and Windows through the events of a folder. If the system gives no events, the watcher compares the time and size of all files, at most once a second. On Windows, an event only says where to look, and the file on the disk decides what changed. There, a file also has to be quiet for a tenth of a second, so a half-written one does not load. The caller sees none of this.

[`Engine/Source/Engine/Core/Private/Core/FileSystem/Objects/MFileWatcher.cpp`](../../Source/Engine/Core/Private/Core/FileSystem/Objects/MFileWatcher.cpp)

## A file is whole or not there

<!-- stop {"id": "system-write", "file": "Engine/Source/Engine/Core/Private/Core/FileSystem/Libraries/LFileSystemLibrary.cpp", "from": "    // Without the target's name, so that a path near", "to": 28, "mark": ["FGuid::NewGuid()", "File.flush()", "std::filesystem::remove(Temporary, Ignored)", "std::filesystem::rename(Temporary, Target, Error)"], "checked": "d9917de624e8"} -->

The program can stop at any moment, also in the middle of a file. So this function never writes over a file. It writes a new one with another name in the same folder, and then renames it over the old one. Who reads the file finds the old text or the new one, never a half. Scenes, settings and saved games are all written here.

[`Engine/Source/Engine/Core/Private/Core/FileSystem/Libraries/LFileSystemLibrary.cpp`](../../Source/Engine/Core/Private/Core/FileSystem/Libraries/LFileSystemLibrary.cpp)

## When a check fails

<!-- stop {"id": "system-check", "file": "Engine/Source/Engine/Core/Private/Core/Misc/Libraries/LCheckLibrary.cpp", "from": "bool LCheckLibrary::Report(", "to": null, "mark": ["LLogLibrary::Error", "File, Line, Message", "LSystemLibrary::IsDebuggerAttached()"], "checked": "33650ed55ca4"} -->

`ENGINE_CHECK` guards what must be true if the code is right. When it is not, the program writes the expression, the file and the line to the log. If a debugger is attached, it halts on the line of the check, with all variables there to see. Then the program ends at once, and does not go on with wrong data. A Shipping build leaves these checks out. What can go wrong in correct code, such as a missing file, is no check: it returns a `TResult` with an error. The engine has no handler of its own for a crash, and saves no memory dump.

[`Engine/Source/Engine/Core/Private/Core/Misc/Libraries/LCheckLibrary.cpp`](../../Source/Engine/Core/Private/Core/Misc/Libraries/LCheckLibrary.cpp)

## After a crash

<!-- stop {"id": "system-lock", "file": "Engine/Source/Engine/Platform/Private/Platform/Objects/MFileLock.cpp", "from": "TResult<TUniquePtr<MFileLock>> MFileLock::Create(", "to": null, "mark": ["GENERIC_WRITE, 0", "FILE_FLAG_DELETE_ON_CLOSE", "Another program holds"], "checked": "f9f0a81a853a"} -->

A program that crashed cannot tell anybody. So the editor lets the system tell. It holds a file open that nobody else may open. Windows closes the file when the program ends, however it ends, and deletes it. The next editor can then take the lock. If it takes the lock and still finds a safety copy of unsaved work, the editor before it did not close in order, and it offers the work back. On other systems this class always gives the lock, so there two editors do not notice each other.

[`Engine/Source/Engine/Platform/Private/Platform/Objects/MFileLock.cpp`](../../Source/Engine/Platform/Private/Platform/Objects/MFileLock.cpp)

## Programs that start programs

<!-- stop {"id": "system-process", "file": "Engine/Source/Engine/Platform/Private/Platform/Objects/MProcess.cpp", "from": "void* MProcess::MakeJob(", "to": null, "mark": ["OpenProcess", "CreateJobObjectW", "AssignProcessToJobObject", "return nullptr"], "checked": "e6e89af56ac3"} -->

The editor starts the build tool, and that starts compilers. When you cancel a build, all of them must stop, but SDL can stop only the program that it started. On Windows, a job object holds a program and all that its programs start, so one call ends the whole tree. On other systems there is none, and `Kill` stops only the first program. This is the pattern of the layer: SDL where it is enough, and a few lines of the system where it is not.

[`Engine/Source/Engine/Platform/Private/Platform/Objects/MProcess.cpp`](../../Source/Engine/Platform/Private/Platform/Objects/MProcess.cpp)

## A service of your own

<!-- stop {"id": "system-own", "file": "Engine/Source/Engine/Platform/Private/Platform/Libraries/LPlatformPathsLibrary.cpp", "from": "FString LPlatformPathsLibrary::GetExecutablePath()", "to": null, "mark": ["#if defined(_WIN32)", "GetModuleFileNameW", "LWideTextLibrary::ToUtf8", "#else", "readlink"], "checked": "ea1863e5f2ee"} -->

To add something that only the system knows:

1. Look if SDL has it. If it does, call SDL and write no second branch.

2. Declare a function in a header of the `Platform` module, with types of the engine only. No header there includes `windows.h`.

3. Write one branch for each system in the `.cpp` file.

4. On Windows, call the function that ends in `W`, and convert the text with `LWideTextLibrary`. The engine uses UTF-8 and `/` everywhere else.

5. Return a `TResult`, or a plain empty value as here, if the system can refuse.

A test in `Platform/Tests` can then start real programs, as `ProcessTests.cpp` does. See [Core types](../Technical/CoreTypes.md).

[`Engine/Source/Engine/Platform/Private/Platform/Libraries/LPlatformPathsLibrary.cpp`](../../Source/Engine/Platform/Private/Platform/Libraries/LPlatformPathsLibrary.cpp)

## What a new system must provide

<!-- stop {"id": "system-new", "file": "Engine/Source/Engine/Core/Private/Core/FileSystem/Objects/MFolderEvents.cpp", "from": "TUniquePtr<MFolderEvents> MFolderEvents::Create(", "to": null, "mark": ["#if defined(_WIN32)", "CreateFileW", "return nullptr;"], "checked": "8e0e522aa521"} -->

A system need not provide everything. This class has events only on Windows. Elsewhere it returns null, and the file watcher takes another way. For a new system, go through these parts:

1. SDL and Vulkan 1.3 must run there. They give the window, the input, the sound and the picture.

2. Search `Core`, `Platform` and `Rendering` for `_WIN32`. Each place has a branch for the others, mostly standard C++ or Linux. Check that it is right for your system, or that it says honestly that there is none.

3. Teach the build tool. It makes programs for Windows only: `Toolchain.cs` has the flags of the compiler and the linker, and `NinjaFile.cs` the names of the programs.

4. Put settings that differ there in `Config/Platforms/<System>.ini` of the project.

5. Run the tests of `Core` and `Platform` first. See [Build system](../Technical/BuildSystem.md).

[`Engine/Source/Engine/Core/Private/Core/FileSystem/Objects/MFolderEvents.cpp`](../../Source/Engine/Core/Private/Core/FileSystem/Objects/MFolderEvents.cpp)
