#pragma once

#include "Core/CoreMinimal.h"

// Recompiles shaders when their files change while running
class MShaderReloader final
{
public: // Types
    /** A shader compiled again */
    struct FCompiled
    {
        /** Its file's name without the extension, such as "Sprite" */
        FString Name;

        /** Its SPIR-V words */
        TArray<uint32> Spirv;
    };

public: // Functions
    /** Watches the .slang files in Directory; an error when the folder cannot be watched */
    [[nodiscard]] static TResult<TUniquePtr<MShaderReloader>> Create(FStringView Directory, FStringView Compiler);

    /** The folder of the engine's shaders, as it was when building; empty in Shipping */
    [[nodiscard]] static FStringView GetEngineShaderDirectory();

    /** The shader compiler that the build used; empty in Shipping */
    [[nodiscard]] static FStringView GetEngineCompiler();

    /** Stops the compiles still running */
    ~MShaderReloader();

    MShaderReloader(const MShaderReloader&) = delete;
    MShaderReloader& operator=(const MShaderReloader&) = delete;

    /** Starts compiling changed shaders and gives those that finished; failures are logged */
    [[nodiscard]] TArray<FCompiled> Update();

    /** The shaders to compile when file Path changes */
    [[nodiscard]] static TArray<FString> FindShadersToCompile(FStringView Path);

private: // Types
    /** A compile that runs */
    struct FCompile
    {
        /** The shader's name */
        FString Name;

        /** Where the compiler writes the SPIR-V */
        FString Output;

        /** The compiler */
        TUniquePtr<class MProcess> Process;

        /** What the compiler printed so far */
        FString Log;
    };

private:
    /** Constructor */
    MShaderReloader(TUniquePtr<class MFileWatcher> InWatcher, FStringView InCompiler);

    /** Starts compiling the file Path, replacing a compile of it that still runs */
    void StartCompile(FStringView Path);

private: // Variables
    /** Watches the shader folder */
    TUniquePtr<class MFileWatcher> Watcher;

    /** The compiler */
    FString Compiler;

    /** The compiles that run */
    TArray<FCompile> Running;
};
