#include "Rendering/MaterialGraphs/Objects/MMaterialShaders.h"

#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialCookLibrary.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialShader.h"
#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"
#include "Rendering/Objects/MShaderCompile.h"
#include "Rendering/Objects/MShaderReloader.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

static constexpr FLogCategory LogMaterialGraphs = FLogCategory("MaterialGraphs");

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
        Work.Compile.Reset();
        Store.DestroyGraph(Work.Result->Pipelines);
    }
}

TSharedPtr<MMaterialShader> MMaterialShaders::Request(const FMaterialCode& Code)
{
    const uint64 Hash = LHashLibrary::Bytes(0, GetBytes(Code.Text));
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
    Work.Text = Code.Text;
    for (int32 Index = 0; Index < static_cast<int32>(EGraphPipeline::Count); ++Index)
    {
        Work.bHas[Index] = MVulkanScenePipelines::HasGraph(static_cast<EGraphPipeline>(Index), Code.Kind, Code.bHoles);
    }
    Work.Result = MakeShared<FResult>();
    Work.Job = Jobs.Start(1, 1, [Result = Work.Result, Text = Work.Text, In = Folder](int32, int32, int32)
    {
        ENGINE_TRACE_SCOPE("MaterialGraphs.Look");
        Result->Key = GetKey(Text);
        const FString Path = LCookedFileLibrary::GetPath(In, Result->Key, LMaterialCookLibrary::Extension);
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
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(MShaderReloader::GetEngineShaderDirectory());
    if (MShaderReloader::GetEngineShaderDirectory().IsEmpty() || Files.IsError())
    {
        return LMaterialCookLibrary::GetGameKey(Text);
    }
    uint64 Key = LHashLibrary::Bytes(0, GetBytes(Text));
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
            Fail(Work, Started.GetError().Message);
        }
        return Started.IsOk();
    }
    TOptional<TResult<TArray<uint32>>> Spirv = Work.Compile->TakeResult();
    if (!Spirv.IsSet())
    {
        return true;
    }
    Work.Compile.Reset();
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
    TResult<TUniquePtr<MShaderCompile>> Started = MShaderCompile::StartText(Work.Text);
    if (Started.IsError())
    {
        return MakeError("{} The shader is not among the files in '{}'.", Started.GetError().Message, Folder);
    }
    Work.Compile = Started.StealValue();
    Work.Step = EStep::Compiling;
    return {};
}

void MMaterialShaders::StartMaking(FWork& Work, bool bKeep)
{
    Work.Step = EStep::Making;
    TArray<EGraphPipeline> Each;
    for (int32 Index = 0; Index < static_cast<int32>(EGraphPipeline::Count); ++Index)
    {
        if (Work.bHas[Index])
        {
            Each.Add(static_cast<EGraphPipeline>(Index));
        }
    }
    const int32 Count = Each.Num();
    Work.Job = Jobs.Start(Count, 1,
        [Which = MoveTemp(Each), Result = Work.Result, In = bKeep ? Folder : FString(), Make = &Pipelines](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            ENGINE_TRACE_SCOPE("MaterialGraphs.Pipeline");
            const int32 Place = static_cast<int32>(Which[Index]);
            const TResult<VkPipeline> Made = Make->CreateGraph(Which[Index], Result->Spirv, "Material graph");
            if (Made.IsError())
            {
                Result->Errors[Place] = Made.GetError().Message;
                continue;
            }
            Result->Pipelines.Handles[Place] = Made.GetValue();
        }

        // Without its file the next start compiles it again, which is slow and nothing worse
        if (Begin == 0 && !In.IsEmpty())
        {
            (void)LMaterialCookLibrary::Save(LCookedFileLibrary::GetPath(In, Result->Key, LMaterialCookLibrary::Extension), Result->Spirv);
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
    ToldError = FString();
}

void MMaterialShaders::Fail(const FWork& Work, FStringView Error)
{
    if (const TSharedPtr<MMaterialShader> Shader = Work.Shader.Pin())
    {
        Shader->Error = FString(Error);
        if (ToldError != Shader->Error)
        {
            LLogLibrary::Error(LogMaterialGraphs, "The shader of a material graph cannot be made: {}", Error);
            ToldError = Shader->Error;
        }
    }
}
