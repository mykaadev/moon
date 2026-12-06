#include "Platform/MProcess.h"

#include <SDL3/SDL.h>

TResult<TUniquePtr<MProcess>> MProcess::Create(const FProcessDesc& Desc)
{
    SDL_Process* const Created = CreatePlatformProcess(Desc, true);
    if (Created == nullptr)
    {
        return MakeError("Cannot start '{}': {}.", Desc.Arguments.IsEmpty() ? FString() : Desc.Arguments[0], SDL_GetError());
    }
    return TUniquePtr<MProcess>(new MProcess(*Created));
}

TResult<void> MProcess::Launch(const FProcessDesc& Desc)
{
    SDL_Process* const Created = CreatePlatformProcess(Desc, false);
    if (Created == nullptr)
    {
        return MakeError("Cannot start '{}': {}.", Desc.Arguments.IsEmpty() ? FString() : Desc.Arguments[0], SDL_GetError());
    }
    SDL_DestroyProcess(Created);
    return {};
}

MProcess::MProcess(SDL_Process& InProcess)
    : Process(&InProcess)
{
}

MProcess::~MProcess()
{
    SDL_DestroyProcess(Process);
}

FString MProcess::ReadOutput()
{
    SDL_IOStream* const Stream = static_cast<SDL_IOStream*>(
        SDL_GetPointerProperty(SDL_GetProcessProperties(Process), SDL_PROP_PROCESS_STDOUT_POINTER, nullptr));
    if (Stream == nullptr)
    {
        return {};
    }

    FString Output;
    char Buffer[4096];
    while (true)
    {
        const size_t BytesRead = SDL_ReadIO(Stream, Buffer, sizeof(Buffer));
        if (BytesRead == 0)
        {
            break;
        }
        Output.Append(FStringView(Buffer, static_cast<int32>(BytesRead)));
    }
    return Output;
}

TOptional<int32> MProcess::GetExitCode()
{
    if (!ExitCode.IsSet())
    {
        int Code = 0;
        if (SDL_WaitProcess(Process, false, &Code))
        {
            ExitCode = static_cast<int32>(Code);
        }
    }
    return ExitCode;
}

void MProcess::Kill()
{
    SDL_KillProcess(Process, true);
}

SDL_Process* MProcess::CreatePlatformProcess(const FProcessDesc& Desc, bool bCaptureOutput)
{
    if (Desc.Arguments.IsEmpty())
    {
        SDL_SetError("No program was given");
        return nullptr;
    }

    TArray<const char*> ArgumentPointers;
    for (const FString& Argument : Desc.Arguments)
    {
        ArgumentPointers.Add(Argument.GetCStr());
    }
    ArgumentPointers.Add(nullptr);

    const SDL_PropertiesID Properties = SDL_CreateProperties();
    SDL_SetPointerProperty(Properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, ArgumentPointers.GetData());
    if (!Desc.WorkingDirectory.IsEmpty())
    {
        SDL_SetStringProperty(Properties, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, Desc.WorkingDirectory.GetCStr());
    }

    if (bCaptureOutput)
    {
        SDL_SetNumberProperty(Properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
        SDL_SetNumberProperty(Properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
        SDL_SetBooleanProperty(Properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    }
    else
    {
        SDL_SetBooleanProperty(Properties, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    }

    SDL_Process* const Created = SDL_CreateProcessWithProperties(Properties);
    SDL_DestroyProperties(Properties);
    return Created;
}
