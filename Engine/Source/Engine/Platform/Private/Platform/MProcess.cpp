#include "Platform/MProcess.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"

#include <SDL3/SDL.h>

TResult<TUniquePtr<MProcess>> MProcess::Create(const FProcessDesc& Desc)
{
    const TResult<SDL_Process*> Created = CreatePlatformProcess(Desc, true);
    ENGINE_RETURN_IF_ERROR(Created);
    return TUniquePtr<MProcess>(new MProcess(*Created.GetValue()));
}

TResult<void> MProcess::Launch(const FProcessDesc& Desc)
{
    const TResult<SDL_Process*> Created = CreatePlatformProcess(Desc, false);
    ENGINE_RETURN_IF_ERROR(Created);
    SDL_DestroyProcess(Created.GetValue());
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

FString MProcess::FindProgram(FStringView Name)
{
#if defined(_WIN32)
    if (!Name.Contains("/") && !Name.Contains("\\") && !Name.Contains("."))
    {
        for (const FString& Folder : FSystem::GetEnvironmentValue("PATH").Split(";", true))
        {
            for (const FStringView Extension : {FStringView(".exe"), FStringView(".cmd"), FStringView(".bat")})
            {
                const FString Path = FPath::Combine(Folder, FString::Format("{}{}", Name, Extension));
                if (FFileSystem::Exists(Path))
                {
                    return Path.Replace("/", "\\");
                }
            }
        }
    }
#endif
    return FString(Name);
}

TResult<SDL_Process*> MProcess::CreatePlatformProcess(const FProcessDesc& Desc, bool bCaptureOutput)
{
    if (Desc.Arguments.IsEmpty())
    {
        return MakeError("Cannot start a program: none was given.");
    }

    const FString Program = FindProgram(Desc.Arguments[0]);
    TArray<const char*> ArgumentPointers;
    for (const FString& Argument : Desc.Arguments)
    {
        ArgumentPointers.Add(ArgumentPointers.IsEmpty() ? Program.GetCStr() : Argument.GetCStr());
    }
    ArgumentPointers.Add(nullptr);

    const SDL_PropertiesID Properties = SDL_CreateProperties();
    SDL_SetPointerProperty(Properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, ArgumentPointers.GetData());
    if (Program.EndsWith(".cmd") || Program.EndsWith(".bat"))
    {
        // SDL breaks a batch file whose folder has spaces, so the shell gets the whole line
        FString Line = FString::Format("\"{}\"", Program);
        for (int32 Index = 1; Index < Desc.Arguments.Num(); ++Index)
        {
            Line.Append(FString::Format(" \"{}\"", Desc.Arguments[Index]));
        }
        SDL_SetStringProperty(Properties, SDL_PROP_PROCESS_CREATE_CMDLINE_STRING, FString::Format("cmd.exe /d /s /c \"{}\"", Line).GetCStr());
    }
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
    if (Created == nullptr)
    {
        return MakeError("Cannot start '{}': {}.", Desc.Arguments[0], SDL_GetError());
    }
    return Created;
}
