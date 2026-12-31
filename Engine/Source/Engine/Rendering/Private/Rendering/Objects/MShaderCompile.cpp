#include "Rendering/Objects/MShaderCompile.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Platform/Objects/MProcess.h"
#include "Platform/Types/PlatformTypes.h"
#include "Rendering/Objects/MShaderReloader.h"

/** What each file of SPIR-V starts with */
static constexpr uint32 SpirvMark = 0x07230203;

TResult<TUniquePtr<MShaderCompile>> MShaderCompile::Start(FStringView Compiler, FStringView Folder, FStringView Source, FStringView Output)
{
    FProcessDesc Desc;
    Desc.Arguments = {FString(Compiler), FString(Source), "-I", FString(Folder), "-target", "spirv", "-fvk-use-entrypoint-name", "-O2", "-o",
        FString(Output)};

    // It then looks its own output over. A shader that breaks the rules of SPIR-V can crash the driver
    Desc.Variables.Add("SLANG_RUN_SPIRV_VALIDATION", "1");
    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Desc);
    ENGINE_RETURN_IF_ERROR(Process);
    return TUniquePtr<MShaderCompile>(new MShaderCompile(Process.StealValue(), Output));
}

TResult<TUniquePtr<MShaderCompile>> MShaderCompile::StartText(FStringView Text)
{
    const FStringView Compiler = MShaderReloader::GetEngineCompiler();
    if (Compiler.IsEmpty())
    {
        return MakeError("This program has no shader compiler.");
    }
    const FString Name = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("moon-shader-{}", FGuid::NewGuid()));
    const FString Source = Name + ".slang";
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(Source, Text));
    TResult<TUniquePtr<MShaderCompile>> Started = Start(Compiler, MShaderReloader::GetEngineShaderDirectory(), Source, Name + ".spv");
    if (Started.IsError())
    {
        (void)LFileSystemLibrary::DeleteFile(Source);
        return Started;
    }
    Started.GetValue()->Source = Source;
    return Started;
}

MShaderCompile::MShaderCompile(TUniquePtr<MProcess> InProcess, FStringView InOutput)
    : Process(MoveTemp(InProcess)), Output(InOutput)
{
}

MShaderCompile::~MShaderCompile()
{
    if (!Process->GetExitCode().IsSet())
    {
        Process->Kill();
    }
    (void)LFileSystemLibrary::DeleteFile(Output);
    if (!Source.IsEmpty())
    {
        (void)LFileSystemLibrary::DeleteFile(Source);
    }
}

TOptional<TResult<TArray<uint32>>> MShaderCompile::TakeResult()
{
    Log += Process->ReadOutput();
    const TOptional<int32> ExitCode = Process->GetExitCode();
    if (!ExitCode.IsSet())
    {
        return {};
    }
    Log += Process->ReadOutput();
    if (ExitCode.GetValue() != 0)
    {
        return TResult<TArray<uint32>>(MakeError("{}", Log.TrimStartAndEnd()));
    }
    return ReadSpirv(Output);
}

TResult<TArray<uint32>> MShaderCompile::ReadSpirv(FStringView Path)
{
    const TResult<TArray<uint8>> Bytes = LFileSystemLibrary::ReadBinaryFile(Path);
    ENGINE_RETURN_IF_ERROR(Bytes);

    // SPIR-V is a list of 32-bit words, written lowest byte first
    const TArray<uint8>& Code = Bytes.GetValue();
    TArray<uint32> Words;
    Words.Reserve(Code.Num() / 4);
    for (int32 Byte = 0; Byte + 3 < Code.Num(); Byte += 4)
    {
        Words.Add(static_cast<uint32>(Code[Byte]) | (static_cast<uint32>(Code[Byte + 1]) << 8)
            | (static_cast<uint32>(Code[Byte + 2]) << 16) | (static_cast<uint32>(Code[Byte + 3]) << 24));
    }
    if (Code.Num() % 4 != 0 || Words.IsEmpty() || Words[0] != SpirvMark)
    {
        return MakeError("The file '{}' holds no SPIR-V.", Path);
    }
    return Words;
}
