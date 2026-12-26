#pragma once

#include "Core/CoreMinimal.h"
#include "Platform/Types/PlatformTypes.h"

// A program this one started, with its output captured
class MProcess final
{
public: // Functions
    /** Starts a program and captures everything it prints */
    [[nodiscard]] static TResult<TUniquePtr<MProcess>> Create(const FProcessDesc& Desc);

    /** Starts a program that runs on its own, with no output captured */
    static TResult<void> Launch(const FProcessDesc& Desc);

    /** Stops tracking the program. Does not stop the program itself, nor those it started */
    ~MProcess();

    MProcess(const MProcess&) = delete;
    MProcess& operator=(const MProcess&) = delete;

    /** Output printed since the previous call. Never waits */
    [[nodiscard]] FString ReadOutput();

    /** The exit code once the program has finished; empty while it runs. Never waits */
    [[nodiscard]] TOptional<int32> GetExitCode();

    /** Forces the program to stop; on Windows, the programs it started stop with it */
    void Kill();

private:
    /** Constructor */
    explicit MProcess(struct SDL_Process& InProcess);

    /** Puts a program that just started into a Windows job of its own; null when there is none */
    [[nodiscard]] static void* MakeJob(struct SDL_Process& Started);

    /** The file of a program named without a folder; Windows alone does not find .cmd and .bat files */
    [[nodiscard]] static FString FindProgram(FStringView Name);

    /** Starts the platform process, capturing its output when bCaptureOutput is true */
    [[nodiscard]] static TResult<struct SDL_Process*> CreatePlatformProcess(const FProcessDesc& Desc, bool bCaptureOutput);

private: // Variables
    /** The platform process. This object owns the tracking handle and releases it */
    struct SDL_Process* Process = nullptr;

    /** The Windows job with the program and all that it starts, or null */
    void* Job = nullptr;

    /** The exit code, once the program has finished */
    TOptional<int32> ExitCode;
};
