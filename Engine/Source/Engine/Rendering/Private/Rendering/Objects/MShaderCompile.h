#pragma once

#include "Core/CoreMinimal.h"

// The shader compiler while it makes the SPIR-V of one file
class MShaderCompile final
{
public: // Functions
    /** Starts Compiler over the .slang file Source, with the options of the build, into Output. Folder has the modules it imports */
    [[nodiscard]] static TResult<TUniquePtr<MShaderCompile>> Start(
        FStringView Compiler, FStringView Folder, FStringView Source, FStringView Output);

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

    /** What it printed so far */
    FString Log;
};
