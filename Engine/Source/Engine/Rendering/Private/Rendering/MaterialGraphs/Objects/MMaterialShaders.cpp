#include "Rendering/MaterialGraphs/Objects/MMaterialShaders.h"

#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"
#include "Rendering/Objects/MShaderCompile.h"
#include "Rendering/Objects/MShaderReloader.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"

static constexpr FLogCategory LogMaterialGraphs = FLogCategory("MaterialGraphs");

/** What the files of these shaders end with */
static constexpr FStringView Extension = "shader";

struct MMaterialShaders::FResult final
{
    /** What names its file */
    uint64 Key = 0;

    /** The SPIR-V words; empty when there is no file */
    TArray<uint32> Spirv;

    /** The pipelines, and why one of them could not be made */
    FGraphPipelines Pipelines;
    FString Errors[static_cast<int32>(EGraphPipeline::Count)];
};

/** The bytes of Text */
static TArrayView<const uint8> GetBytes(FStringView Text)
{
    return TArrayView<const uint8>(reinterpret_cast<const uint8*>(Text.GetData()), Text.Len());
}

MMaterialShaders::MMaterialShaders(MVulkanAssetStore& InStore, const MVulkanScenePipelines& InPipelines, MJobSystem& InJobs, FStringView InFolder)
    : Store(InStore), Pipelines(InPipelines), Jobs(InJobs), Folder(InFolder)
{
}

MMaterialShaders::~MMaterialShaders()
{
    for (FWork& Work : Works)
    {
        Jobs.Wait(Work.Job);
        EndCompile(Work);
        Store.DestroyGraph(Work.Result->Pipelines);
    }
}

TSharedPtr<MMaterialShader> MMaterialShaders::Request(FStringView Text)
{
    const uint64 Hash = LHashLibrary::Bytes(0, GetBytes(Text));
    if (const TWeakPtr<MMaterialShader>* const Known = Shaders.Find(Hash))
    {
        if (TSharedPtr<MMaterialShader> Shader = Known->Pin())
        {
            return Shader;
        }
    }
    TSharedPtr<MMaterialShader> Shader = MakeShared<MMaterialShader>(Store);
    Shaders.Add(Hash, TWeakPtr<MMaterialShader>(Shader));
    FWork& Work = Works.Emplace();
    Work.Shader = TWeakPtr<MMaterialShader>(Shader);
    Work.Text = FString(Text);
    Work.Result = MakeShared<FResult>();
    Work.Job = Jobs.Start(1, 1, [Result = Work.Result, Code = Work.Text, In = Folder](int32, int32, int32)
    {
        ENGINE_TRACE_SCOPE("MaterialGraphs.Look");
        Result->Key = GetKey(Code);
        const FString Path = LCookedFileLibrary::GetPath(In, Result->Key, Extension);
        TResult<TArray<uint32>> Kept = LFileSystemLibrary::IsFile(Path) ? MShaderCompile::ReadSpirv(Path) : TResult<TArray<uint32>>(TArray<uint32>());
        if (Kept.IsOk())
        {
            Result->Spirv = Kept.StealValue();
        }
    });
    return Shader;
}

uint64 MMaterialShaders::GetKey(FStringView Text)
{
    uint64 Key = LHashLibrary::Bytes(0, GetBytes(Text));
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(MShaderReloader::GetEngineShaderDirectory());
    if (Files.IsError())
    {
        return Key;
    }
    for (const FString& File : *Files)
    {
        const TResult<FString> Module = File.EndsWith(".slang") ? LFileSystemLibrary::ReadTextFile(File) : TResult<FString>(FString());
        if (Module.IsOk())
        {
            Key = LHashLibrary::Bytes(Key, GetBytes(*Module));
        }
    }
    return Key;
}

void MMaterialShaders::Update()
{
    if (Works.IsEmpty())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("MaterialGraphs.Shaders");
    for (int32 Index = 0; Index < Works.Num();)
    {
        if (Advance(Works[Index]))
        {
            ++Index;
        }
        else
        {
            Works.RemoveAt(Index);
        }
    }
}

bool MMaterialShaders::Advance(FWork& Work)
{
    const bool bThread = Work.Step == EStep::Looking || Work.Step == EStep::Making;
    if (bThread && !MJobSystem::IsDone(Work.Job))
    {
        return true;
    }
    if (Work.Step == EStep::Making)
    {
        Finish(Work);
        return false;
    }

    // A graph that changes again while its last shader is made needs only the newest one
    if (!Work.Shader.Pin().IsValid())
    {
        EndCompile(Work);
        return false;
    }
    if (Work.Step == EStep::Looking)
    {
        if (!Work.Result->Spirv.IsEmpty())
        {
            StartMaking(Work, false);
            return true;
        }
        Work.Step = EStep::Queued;
    }
    if (Work.Step == EStep::Queued)
    {
        int32 Running = 0;
        for (const FWork& Each : Works)
        {
            Running += Each.Step == EStep::Compiling ? 1 : 0;
        }
        if (Running >= MaxCompiles)
        {
            return true;
        }
        const TResult<void> Started = StartCompile(Work);
        if (Started.IsError())
        {
            EndCompile(Work);
            Fail(Work, Started.GetError().Message);
        }
        return Started.IsOk();
    }
    TOptional<TResult<TArray<uint32>>> Spirv = Work.Compile->TakeResult();
    if (!Spirv.IsSet())
    {
        return true;
    }
    EndCompile(Work);
    if (Spirv->IsError())
    {
        Fail(Work, Spirv->GetError().Message);
        return false;
    }
    Work.Result->Spirv = Spirv->StealValue();
    StartMaking(Work, true);
    return true;
}

TResult<void> MMaterialShaders::StartCompile(FWork& Work) const
{
    const FStringView Compiler = MShaderReloader::GetEngineCompiler();
    if (Compiler.IsEmpty())
    {
        return MakeError("This program has no shader compiler, and the shader is not among the files in '{}'.", Folder);
    }
    const FString Name = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(),
        FString::Format("moon-material-{}-{}", Work.Result->Key, reinterpret_cast<uintptr_t>(this)));
    Work.Source = Name + ".slang";
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(Work.Source, Work.Text));
    TResult<TUniquePtr<MShaderCompile>> Started =
        MShaderCompile::Start(Compiler, MShaderReloader::GetEngineShaderDirectory(), Work.Source, Name + ".spv");
    ENGINE_RETURN_IF_ERROR(Started);
    Work.Compile = Started.StealValue();
    Work.Step = EStep::Compiling;
    return {};
}

void MMaterialShaders::EndCompile(FWork& Work)
{
    Work.Compile.Reset();
    if (!Work.Source.IsEmpty())
    {
        (void)LFileSystemLibrary::DeleteFile(Work.Source);
        Work.Source.Clear();
    }
}

void MMaterialShaders::StartMaking(FWork& Work, bool bKeep)
{
    Work.Step = EStep::Making;
    Work.Job = Jobs.Start(static_cast<int32>(EGraphPipeline::Count), 1,
        [Result = Work.Result, In = bKeep ? Folder : FString(), Make = &Pipelines](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            ENGINE_TRACE_SCOPE("MaterialGraphs.Pipeline");
            const TResult<VkPipeline> Made = Make->CreateGraph(static_cast<EGraphPipeline>(Index), Result->Spirv, "Material graph");
            if (Made.IsError())
            {
                Result->Errors[Index] = Made.GetError().Message;
                continue;
            }
            Result->Pipelines.Handles[Index] = Made.GetValue();
        }

        // Without its file the next start compiles it again, which is slow and nothing worse
        if (Begin == 0 && !In.IsEmpty())
        {
            const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Result->Spirv.GetData()), Result->Spirv.Num() * 4);
            if (LFileSystemLibrary::CreateDirectories(In).IsOk())
            {
                (void)LFileSystemLibrary::WriteBinaryFile(LCookedFileLibrary::GetPath(In, Result->Key, Extension), Bytes);
            }
        }
    });
}

void MMaterialShaders::Finish(FWork& Work)
{
    FString Error;
    for (const FString& Each : Work.Result->Errors)
    {
        Error = Error.IsEmpty() ? Each : Error;
    }
    const TSharedPtr<MMaterialShader> Shader = Work.Shader.Pin();
    if (!Error.IsEmpty() || !Shader.IsValid())
    {
        Store.DestroyGraph(Work.Result->Pipelines);
        if (!Error.IsEmpty())
        {
            Fail(Work, Error);
        }
        return;
    }
    const TResult<uint32> Number = Store.AddGraph(Work.Result->Pipelines);
    if (Number.IsError())
    {
        Store.DestroyGraph(Work.Result->Pipelines);
        Fail(Work, Number.GetError().Message);
        return;
    }
    Shader->Number = Number.GetValue();
}

void MMaterialShaders::Fail(const FWork& Work, FStringView Error)
{
    if (const TSharedPtr<MMaterialShader> Shader = Work.Shader.Pin())
    {
        LLogLibrary::Error(LogMaterialGraphs, "The shader of a material graph cannot be made: {}", Error);
        Shader->Error = FString(Error);
    }
}
