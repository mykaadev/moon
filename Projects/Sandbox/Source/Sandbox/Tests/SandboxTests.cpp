#include "Benchmarks/Library/FSceneBenchmarkReport.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Physics3D/Library/FPhysics3DContentCheck.h"
#include "Physics3D/MPhysics3D.h"
#include "Platform/Library/FPlatformPaths.h"
#include "SceneMenu/Library/FSandboxSceneList.h"

#include <doctest/doctest.h>

TEST_CASE("Every mesh of the Sandbox content works in the physics")
{
    MComponentRegistry Types;
    MPhysics3D::RegisterComponents(Types);
    MJobSystem Jobs(3);
    const FString ContentDirectory = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
    const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, Types, &Jobs);
    INFO(doctest::String(Checked.IsOk() ? "" : Checked.GetError().Message.GetCStr()));
    REQUIRE(Checked.IsOk());

    // The light reference's meshes; no collider names a height map
    CHECK(Checked.GetValue() > 0);
}

TEST_CASE("A test bench scene is found by its path or its name, in any case")
{
    const FSandboxScene Scenes[] = {
        {.Feature = "Lights", .Name = "LocalLights", .Id = {}},
        {.Feature = "Shadows", .Name = "CutoutShadow", .Id = {}},
    };
    CHECK(FSandboxSceneList::FindByPath(Scenes, "Shadows/CutoutShadow") == 1);
    CHECK(FSandboxSceneList::FindByPath(Scenes, "lights/locallights") == 0);
    CHECK(FSandboxSceneList::FindByPath(Scenes, "CutoutShadow") == 1);
    CHECK(FSandboxSceneList::FindByPath(Scenes, "Lights/CutoutShadow") == IndexNone);
    CHECK(FSandboxSceneList::GetPath(Scenes[0]) == "Lights/LocalLights");
}

TEST_CASE("The scene benchmarks' report shows each scene's change from an earlier run")
{
    const FSceneBenchmark Earlier[] = {{.Scene = "Lights/LocalLights", .bPassed = true, .FrameMs = 2.0}};
    const FSceneBenchmark Results[] = {
        {.Scene = "Lights/LocalLights", .bPassed = true, .AverageFps = 400.0, .FrameMs = 2.5},
        {.Scene = "Shadows/CutoutShadow", .bPassed = true, .FrameMs = 1.0},
        {.Scene = "Shadows/Fence"},
    };
    REQUIRE(FSceneBenchmarkReport::GetChange(Results[0], Earlier).IsSet());
    CHECK(FSceneBenchmarkReport::GetChange(Results[0], Earlier).GetValue() == doctest::Approx(25.0));
    CHECK_FALSE(FSceneBenchmarkReport::GetChange(Results[1], Earlier).IsSet());

    const FString Markdown = FSceneBenchmarkReport::WriteMarkdown(Results, Earlier, "Test run.");
    CHECK(Markdown.View().Contains("| Lights/LocalLights | 400.0 |"));
    CHECK(Markdown.View().Contains("| +25.0% |"));
    CHECK(Markdown.View().Contains("| Shadows/Fence | failed |"));
    const FString Json = FSceneBenchmarkReport::WriteJson(Results, Earlier, "Test run.");
    CHECK(Json.View().Contains("\"FrameChangePercent\":25"));
    CHECK(FSceneBenchmarkReport::WriteChanges(Results, Earlier).Num() == 1);
    CHECK(FSceneBenchmarkReport::GetFileName("Shadows/Fence") == "Shadows.Fence.toml");
}
