#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"

// Makes the shaders of material graphs away from the main thread. What the compiler gives stays in a file, so that the next
// start needs no compiler
class MMaterialShaders final
{
public: // Functions
    /** Makes shaders for InStore as InPipelines says, on the threads of InJobs, and keeps them in the folder InFolder */
    MMaterialShaders(class MVulkanAssetStore& InStore, const class MVulkanScenePipelines& InPipelines, class MJobSystem& InJobs, FStringView InFolder);

    /** Waits for the threads, and drops what is not finished */
    ~MMaterialShaders();

    MMaterialShaders(const MMaterialShaders&) = delete;
    MMaterialShaders& operator=(const MMaterialShaders&) = delete;

    /** The shader of Code, which starts to be made when nobody has it yet */
    [[nodiscard]] TSharedPtr<class MMaterialShader> Request(const struct FMaterialCode& Code);

    /** Takes each unfinished shader one step on. Never waits */
    void Update();

    /** True while shaders are unfinished */
    [[nodiscard]] bool IsBusy() const { return !Works.IsEmpty(); }

private: // Types
    /** What the threads give back */
    struct FResult;

    /** What comes next for a shader */
    enum class EStep : uint8
    {
        /** A thread looks for it among the files */
        Looking,

        /** It waits for a compiler */
        Queued,

        /** A compiler runs */
        Compiling,

        /** A thread makes its pipelines */
        Making,
    };

    /** A shader that is not finished */
    struct FWork final
    {
        /** The shader; nobody needs it any more once this is gone */
        TWeakPtr<class MMaterialShader> Shader;

        /** Its code, by EGraphPipeline which pipelines that has */
        FString Text;
        bool bHas[static_cast<int32>(EGraphPipeline::Count)] = {};

        /** What it waits for */
        EStep Step = EStep::Looking;

        /** The work of the threads, and what they give back */
        FJobHandle Job;
        TSharedPtr<FResult> Result;

        /** The compiler, while it runs */
        TUniquePtr<class MShaderCompile> Compile;
    };

private: // Functions
    /** Takes Work one step on; false once it is finished */
    [[nodiscard]] bool Advance(FWork& Work);

    /** Starts a compiler for Work */
    [[nodiscard]] TResult<void> StartCompile(FWork& Work) const;

    /** Starts to make the pipelines of Work, whose SPIR-V is there. bKeep also writes it to its file */
    void StartMaking(FWork& Work, bool bKeep);

    /** Gives the pipelines of Work to its shader */
    void Finish(FWork& Work);

    /** Says in the shader of Work why it cannot be made, and in the log when that did not say so last */
    void Fail(const FWork& Work, FStringView Error);

    /** A hash of Text and of the engine's own shader code, which it imports. A game, which has no such code, finds the cooked shader by it */
    [[nodiscard]] static uint64 GetKey(FStringView Text);

private: // Variables
    /** How many compilers run at once */
    static constexpr int32 MaxCompiles = 4;

    /** Where the pipelines go */
    class MVulkanAssetStore& Store;

    /** The last mistake in the log since a shader was made: a material and the pictures of its nodes share their code */
    FString ToldError;

    /** What makes them */
    const class MVulkanScenePipelines& Pipelines;

    /** The threads */
    class MJobSystem& Jobs;

    /** Where the files are */
    FString Folder;

    /** The shaders by a hash of their code, while somebody has them */
    TMap<uint64, TWeakPtr<class MMaterialShader>> Shaders;

    /** Those that are not finished, in the order that they were asked for */
    TArray<FWork> Works;
};
