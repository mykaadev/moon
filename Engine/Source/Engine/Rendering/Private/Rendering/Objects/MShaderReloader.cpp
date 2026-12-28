#include "Rendering/Objects/MShaderReloader.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Objects/MFileWatcher.h"
#include "Rendering/Objects/MShaderCompile.h"

static constexpr FLogCategory LogShaders = FLogCategory("Shaders");

TResult<TUniquePtr<MShaderReloader>> MShaderReloader::Create(FStringView Directory, FStringView Compiler)
{
    TResult<TUniquePtr<MFileWatcher>> Watcher = MFileWatcher::Create(Directory);
    ENGINE_RETURN_IF_ERROR(Watcher);
    return TUniquePtr<MShaderReloader>(new MShaderReloader(Watcher.StealValue(), Compiler));
}

FStringView MShaderReloader::GetEngineShaderDirectory()
{
#if defined(ENGINE_SHADER_DIRECTORY)
    return ENGINE_SHADER_DIRECTORY;
#else
    return {};
#endif
}

FStringView MShaderReloader::GetEngineCompiler()
{
#if defined(ENGINE_SHADER_COMPILER)
    return ENGINE_SHADER_COMPILER;
#else
    return {};
#endif
}

MShaderReloader::MShaderReloader(TUniquePtr<MFileWatcher> InWatcher, FStringView InCompiler)
    : Watcher(MoveTemp(InWatcher)),
      Compiler(InCompiler)
{
}

MShaderReloader::~MShaderReloader() = default;

TArray<MShaderReloader::FCompiled> MShaderReloader::Update()
{
    ENGINE_TRACE_SCOPE("Shaders.PollChanges");
    for (const FFileChange& Change : Watcher->Poll())
    {
        if (Change.Change != EFileChange::Removed && Change.Path.EndsWith(".slang"))
        {
            for (const FString& Shader : FindShadersToCompile(Change.Path))
            {
                StartCompile(Shader);
            }
        }
    }

    TArray<FCompiled> Compiled;
    for (int32 Index = Running.Num() - 1; Index >= 0; --Index)
    {
        FCompile& Compile = Running[Index];
        TOptional<TResult<TArray<uint32>>> Spirv = Compile.Compile->TakeResult();
        if (!Spirv.IsSet())
        {
            continue;
        }
        if (Spirv->IsError())
        {
            LLogLibrary::Error(LogShaders, "The shader {} did not compile: {}", Compile.Name, Spirv->GetError().Message);
        }
        else
        {
            FCompiled Shader;
            Shader.Name = Compile.Name;
            Shader.Spirv = Spirv->StealValue();
            Compiled.Add(MoveTemp(Shader));
        }
        Running.RemoveAt(Index);
    }
    return Compiled;
}

TArray<FString> MShaderReloader::FindShadersToCompile(FStringView Path)
{
    // A shader with entry points of its own compiles itself
    TArray<FString> Shaders;
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
    if (Text.IsError() || Text.GetValue().Contains("[shader("))
    {
        Shaders.Add(FString(Path));
        return Shaders;
    }

    // A module is shared code with no entry points, so the shaders that import it are compiled
    const FString Import = FString::Format("import {};", LPathLibrary::GetBaseFileName(Path));
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(LPathLibrary::GetDirectory(Path));
    if (Files.IsOk())
    {
        for (const FString& File : Files.GetValue())
        {
            if (!File.EndsWith(".slang"))
            {
                continue;
            }
            const TResult<FString> Importer = LFileSystemLibrary::ReadTextFile(File);
            if (Importer.IsError() || !Importer.GetValue().Contains(Import))
            {
                continue;
            }
            if (Importer.GetValue().Contains("[shader("))
            {
                Shaders.AddUnique(File);
                continue;
            }
            for (const FString& Shader : FindShadersToCompile(File))
            {
                if (Shader != File)
                {
                    Shaders.AddUnique(Shader);
                }
            }
        }
    }
    if (Shaders.IsEmpty())
    {
        Shaders.Add(FString(Path));
    }
    return Shaders;
}

void MShaderReloader::StartCompile(FStringView Path)
{
    const FString Name = LPathLibrary::GetBaseFileName(Path);
    for (int32 Index = Running.Num() - 1; Index >= 0; --Index)
    {
        if (Running[Index].Name == Name)
        {
            Running.RemoveAt(Index);
        }
    }

    const FString Output = LPathLibrary::Combine(
        LFileSystemLibrary::GetTempDirectory(), FString::Format("moon-{}-{}.spv", Name, reinterpret_cast<uintptr_t>(this)));
    TResult<TUniquePtr<MShaderCompile>> Compile = MShaderCompile::Start(Compiler, LPathLibrary::GetDirectory(Path), Path, Output);
    if (Compile.IsError())
    {
        LLogLibrary::Error(LogShaders, "Cannot start the shader compiler: {}", Compile.GetError().Message);
        return;
    }
    LLogLibrary::Info(LogShaders, "Compiling the shader {}.", Name);
    FCompile Started;
    Started.Name = Name;
    Started.Compile = Compile.StealValue();
    Running.Add(MoveTemp(Started));
}
