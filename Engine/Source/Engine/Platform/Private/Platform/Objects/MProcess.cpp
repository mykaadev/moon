#include "Platform/Objects/MProcess.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <SDL3/SDL.h>

#if defined(_WIN32)
    #include <windows.h>
#endif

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
    : Process(&InProcess),
      Job(MakeJob(InProcess))
{
}

MProcess::~MProcess()
{
#if defined(_WIN32)
    // The programs in the job run on without it
    if (Job != nullptr)
    {
        CloseHandle(Job);
    }
#endif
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
#if defined(_WIN32)
    if (Job != nullptr && TerminateJobObject(Job, 1))
    {
        return;
    }
#endif
    SDL_KillProcess(Process, true);
}

void* MProcess::MakeJob([[maybe_unused]] SDL_Process& Started)
{
#if defined(_WIN32)
    // SDL_KillProcess stops one program only: a killed cmd.exe leaves what it started. A job takes in every program that
    // its programs start from now on; SDL cannot start a program paused, so one it starts at this very moment is missed
    const Sint64 Id = SDL_GetNumberProperty(SDL_GetProcessProperties(&Started), SDL_PROP_PROCESS_PID_NUMBER, 0);
    const HANDLE Program = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(Id));
    if (Program == nullptr)
    {
        return nullptr;
    }
    HANDLE NewJob = CreateJobObjectW(nullptr, nullptr);
    if (NewJob != nullptr && !AssignProcessToJobObject(NewJob, Program))
    {
        CloseHandle(NewJob);
        NewJob = nullptr;
    }
    CloseHandle(Program);
    return NewJob;
#else
    return nullptr;
#endif
}

FString MProcess::FindProgram(FStringView Name)
{
#if defined(_WIN32)
    if (!Name.Contains("/") && !Name.Contains("\\") && !Name.Contains("."))
    {
        for (const FString& Folder : LSystemLibrary::GetEnvironmentValue("PATH").Split(";", true))
        {
            for (const FStringView Extension : {FStringView(".exe"), FStringView(".cmd"), FStringView(".bat")})
            {
                const FString Path = LPathLibrary::Combine(Folder, FString::Format("{}{}", Name, Extension));
                if (LFileSystemLibrary::Exists(Path))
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
        // SDL breaks a batch file whose folder has spaces, so the shell gets the whole line. A quote in an argument is
        // written twice, which programs read as one
        FString Line = FString::Format("\"{}\"", Program);
        for (int32 Index = 1; Index < Desc.Arguments.Num(); ++Index)
        {
            Line.Append(FString::Format(" \"{}\"", Desc.Arguments[Index].Replace("\"", "\"\"")));
        }
        SDL_SetStringProperty(Properties, SDL_PROP_PROCESS_CREATE_CMDLINE_STRING, FString::Format("cmd.exe /d /s /c \"{}\"", Line).GetCStr());
    }
    if (!Desc.WorkingDirectory.IsEmpty())
    {
        SDL_SetStringProperty(Properties, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, Desc.WorkingDirectory.GetCStr());
    }

    SDL_Environment* const Environment = Desc.Variables.IsEmpty() ? nullptr : SDL_CreateEnvironment(true);
    for (const auto& [Name, Value] : Desc.Variables)
    {
        SDL_SetEnvironmentVariable(Environment, Name.GetCStr(), Value.GetCStr(), true);
    }
    if (Environment != nullptr)
    {
        SDL_SetPointerProperty(Properties, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, Environment);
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
    SDL_DestroyEnvironment(Environment);
    if (Created == nullptr)
    {
        return MakeError("Cannot start '{}': {}.", Desc.Arguments[0], SDL_GetError());
    }
    return Created;
}
