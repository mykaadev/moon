#pragma once

#include "Core/CoreMinimal.h"

// The shader compiler while it makes the SPIR-V of one file
class MShaderCompile final
{
public: // Functions
    /** Starts Compiler over the .slang file Source, with the options of the build, into Output. Folder has the modules it imports */
    [[nodiscard]] static TResult<TUniquePtr<MShaderCompile>> Start(
        FStringView Compiler, FStringView Folder, FStringView Source, FStringView Output);

    /** Starts the engine's compiler over Text, which can import the engine's modules. A program for players has no compiler */
    [[nodiscard]] static TResult<TUniquePtr<MShaderCompile>> StartText(FStringView Text);

    /** Stops the compiler when it still runs, and deletes its output */
    ~MShaderCompile();

    MShaderCompile(const MShaderCompile&) = delete;
    MShaderCompile& operator=(const MShaderCompile&) = delete;

    /** The SPIR-V words, or what the compiler says is wrong; empty while it runs. Never waits */
    [[nodiscard]] TOptional<TResult<TArray<uint32>>> TakeResult();

    /** The SPIR-V words in the file Path */
    [[nodiscard]] static TResult<TArray<uint32>> ReadSpirv(FStringView Path);

private: // Functions
    /** Constructor */
    MShaderCompile(TUniquePtr<class MProcess> InProcess, FStringView InOutput);

private: // Variables
    /** The compiler */
    TUniquePtr<class MProcess> Process;

    /** The file that it writes */
    FString Output;

    /** The file that it reads, when that goes away with this one; empty otherwise */
    FString Source;

    /** What it printed so far */
    FString Log;
};
