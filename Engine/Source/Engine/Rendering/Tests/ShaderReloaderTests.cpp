#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/FGuid.h"
#include "Rendering/MShaderReloader.h"

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

// A shader that compiles
static constexpr FStringView GoodShader = R"(
[shader("fragment")]
float4 FragmentMain() : SV_Target
{
    return float4(1.0, 0.5, 0.25, 1.0);
}
)";

// A module with no entry points, and a shader that imports it
static constexpr FStringView TintModule = R"(
float4 Tint()
{
    return float4(0.5, 0.5, 1.0, 1.0);
}
)";
static constexpr FStringView TintedShader = R"(
import Tint;

[shader("fragment")]
float4 FragmentMain() : SV_Target
{
    return Tint();
}
)";

// Updates Reloader about every 20 ms until a shader compiles or a minute passes, as the compiler is slow on a busy
// machine
static TArray<MShaderReloader::FCompiled> WaitForCompile(MShaderReloader& Reloader)
{
    for (int32 Tick = 0; Tick < 3000; ++Tick)
    {
        TArray<MShaderReloader::FCompiled> Compiled = Reloader.Update();
        if (!Compiled.IsEmpty())
        {
            return Compiled;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return {};
}

TEST_CASE("A changed shader file is compiled again to SPIR-V")
{
    if (MShaderReloader::GetEngineCompiler().IsEmpty())
    {
        return;
    }
    const FString Directory =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-Shaders-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    TResult<TUniquePtr<MShaderReloader>> Reloader =
        MShaderReloader::Create(Directory, MShaderReloader::GetEngineCompiler());
    REQUIRE(Reloader.IsOk());

    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Directory, "Glow.slang"), GoodShader).IsOk());
    const TArray<MShaderReloader::FCompiled> Compiled = WaitForCompile(*Reloader.GetValue());
    REQUIRE(Compiled.Num() == 1);
    CHECK(Compiled[0].Name == "Glow");
    REQUIRE(!Compiled[0].Spirv.IsEmpty());
    CHECK(Compiled[0].Spirv[0] == 0x07230203u);

    Reloader.GetValue().Reset();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A changed shared file compiles the shaders that import it, and only those")
{
    const FString Directory =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-Imports-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    const FString Shared = FPath::Combine(Directory, "Shared.slang");
    const FString Importer = FPath::Combine(Directory, "Glow.slang");
    const FString Other = FPath::Combine(Directory, "Plain.slang");
    REQUIRE(FFileSystem::WriteTextFile(
        Shared, "// module Shared; is only a comment here\nfloat Half(float X) { return X * 0.5; }\n")
            .IsOk());
    REQUIRE(FFileSystem::WriteTextFile(Importer, FString::Format("import Shared;\n{}", GoodShader)).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(Other, GoodShader).IsOk());

    const TArray<FString> FromShared = MShaderReloader::FindShadersToCompile(Shared);
    REQUIRE(FromShared.Num() == 1);
    CHECK(FPath::GetBaseFileName(FromShared[0]) == "Glow");
    const TArray<FString> FromOther = MShaderReloader::FindShadersToCompile(Other);
    REQUIRE(FromOther.Num() == 1);
    CHECK(FromOther[0] == Other);

    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A changed shared file compiles the shaders that reach it through another module, not that module")
{
    const FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-Nested-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    const FString Shared = FPath::Combine(Directory, "Shared.slang");
    const FString Middle = FPath::Combine(Directory, "Middle.slang");
    const FString Importer = FPath::Combine(Directory, "Glow.slang");
    REQUIRE(FFileSystem::WriteTextFile(Shared, "float Half(float X) { return X * 0.5; }\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(Middle, "import Shared;\nfloat Quarter(float X) { return Half(Half(X)); }\n").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(Importer, FString::Format("import Shared;\nimport Middle;\n{}", GoodShader)).IsOk());

    const TArray<FString> FromShared = MShaderReloader::FindShadersToCompile(Shared);
    REQUIRE(FromShared.Num() == 1);
    CHECK(FPath::GetBaseFileName(FromShared[0]) == "Glow");

    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}

TEST_CASE("A changed module compiles the shaders that import it again")
{
    if (MShaderReloader::GetEngineCompiler().IsEmpty())
    {
        return;
    }
    const FString Directory =
        FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("EngineTests-Shaders-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Directory).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Directory, "Tint.slang"), TintModule).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Directory, "Tinted.slang"), TintedShader).IsOk());
    TResult<TUniquePtr<MShaderReloader>> Reloader =
        MShaderReloader::Create(Directory, MShaderReloader::GetEngineCompiler());
    REQUIRE(Reloader.IsOk());

    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Directory, "Tint.slang"), TintModule).IsOk());
    const TArray<MShaderReloader::FCompiled> Compiled = WaitForCompile(*Reloader.GetValue());
    REQUIRE(Compiled.Num() == 1);
    CHECK(Compiled[0].Name == "Tinted");
    REQUIRE(!Compiled[0].Spirv.IsEmpty());
    CHECK(Compiled[0].Spirv[0] == 0x07230203u);

    Reloader.GetValue().Reset();
    (void)FFileSystem::DeleteDirectoryRecursively(Directory);
}
