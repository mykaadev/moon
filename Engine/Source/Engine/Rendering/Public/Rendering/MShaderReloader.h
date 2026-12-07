#pragma once

#include "CoreMinimal.h"

// Compiles shaders again when their files change, while the program runs, so a shader can be
// changed without building. Debug and Development builds only
//
//     for (const MShaderReloader::FCompiled& Shader : Reloader->Update()) { ... Shader.Spirv ... }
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
    /**
     * Watches the .slang files in Directory and compiles them with Compiler; an error when the folder cannot be watched
     */
    [[nodiscard]] static TResult<TUniquePtr<MShaderReloader>> Create(FStringView Directory, FStringView Compiler);

    /** The folder of the engine's shaders, as it was when building; empty in Shipping */
    [[nodiscard]] static FStringView GetEngineShaderDirectory();

    /** The shader compiler that the build used; empty in Shipping */
    [[nodiscard]] static FStringView GetEngineCompiler();

    /** Stops the compiles still running */
    ~MShaderReloader();

    MShaderReloader(const MShaderReloader&) = delete;
    MShaderReloader& operator=(const MShaderReloader&) = delete;

    /**
     * Starts compiling the shaders whose files changed, and gives those that compiled since the last call. A failed
     * compile logs the compiler's message
     */
    [[nodiscard]] TArray<FCompiled> Update();

    /**
     * The shaders to compile when the file Path changes: Path itself when it has entry points; for a module without,
     * the shaders of its folder that import it directly or through other modules, or Path itself when none does
     */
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
