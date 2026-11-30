#pragma once

#include "CoreMinimal.h"

// How to start a program
struct FProcessDesc final
{
    /** The program to run, then its arguments */
    TArray<FString> Arguments;

    /** The directory the program starts in. Empty means the current directory */
    FString WorkingDirectory;
};

// A program that this one started, with its output captured
//
//     TResult<TUniquePtr<MProcess>> Build = MProcess::Create({.Arguments = {"cmake", "--version"}});
//     // each frame:
//     Log += Build.GetValue()->ReadOutput();
//     if (TOptional<int32> ExitCode = Build.GetValue()->GetExitCode()) { ... finished ... }
class MProcess final
{
public: // Functions
    /** Starts a program and captures everything that it prints, standard output and standard error together */
    [[nodiscard]] static TResult<TUniquePtr<MProcess>> Create(const FProcessDesc& Desc);

    /** Starts a program that runs on its own. Its output is not captured and its exit code is not reported */
    static TResult<void> Launch(const FProcessDesc& Desc);

    /** Stops tracking the program. Does not stop the program itself */
    ~MProcess();

    MProcess(const MProcess&) = delete;
    MProcess& operator=(const MProcess&) = delete;

    /** Output printed since the previous call. Never waits */
    [[nodiscard]] FString ReadOutput();

    /** The exit code once the program has finished; empty while it runs. Never waits */
    [[nodiscard]] TOptional<int32> GetExitCode();

    /** Forces the program to stop */
    void Kill();

private:
    /** Constructor */
    explicit MProcess(struct SDL_Process& InProcess);

    /** Starts the platform process, or returns null with the reason in the platform error */
    [[nodiscard]] static struct SDL_Process* CreatePlatformProcess(const FProcessDesc& Desc, bool bCaptureOutput);

private: // Variables
    /** The platform process. This object owns the tracking handle and releases it */
    struct SDL_Process* Process = nullptr;

    /** The exit code, once the program has finished */
    TOptional<int32> ExitCode;
};
