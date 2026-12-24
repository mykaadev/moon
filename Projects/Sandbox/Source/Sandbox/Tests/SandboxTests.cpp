#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Benchmark/MBenchmark.h"
#include "Benchmarks/Library/FSceneBenchmarkReport.h"
#include "Components/MComponentRegistry.h"
#include "ContentChecks/Library/FPhysics3DContentCheck.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "GameUI/Library/FWidgetFile.h"
#include "GameUI/Library/FWidgetTrees.h"
#include "GameUI/MWidgetTypes.h"
#include "Jobs/MJobSystem.h"
#include "Localization/FLocalizationAssetTypes.h"
#include "Localization/Library/FLanguageFile.h"
#include "Misc/FGuid.h"
#include "Modules/FTestRegistries.h"
#include "Modules/MRegistries.h"
#include "Platform/Library/FPlatformPaths.h"
#include "SceneMenu/Library/FSandboxSceneList.h"
#include "Texts/Library/FLanguageJoin.h"
#include "Texts/MProjectTextSearch.h"

#include <doctest/doctest.h>

TEST_CASE("Every mesh of the Sandbox content works in the physics")
{
    const MComponentRegistry& Types = FTestRegistries::GetLinked().GetRegistry<MComponentRegistry>();
    MJobSystem Jobs(3);
    const FString ContentDirectory = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
    const TResult<int32> Checked = FPhysics3DContentCheck::CheckFolder(ContentDirectory, FTestRegistries::GetLinked().GetRegistry<MAssetTypes>(), Types, &Jobs);
    INFO(doctest::String(Checked.IsOk() ? "" : Checked.GetError().Message.GetCStr()));
    REQUIRE(Checked.IsOk());

    // The light reference's meshes; no collider names a height map
    CHECK(Checked.GetValue() > 0);
}

TEST_CASE("The Sandbox has a name for its own language, and the words of the status screen in French")
{
    const FString ContentDirectory = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
    const TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(ContentDirectory, FTestRegistries::GetLinked().GetRegistry<MAssetTypes>());
    REQUIRE(Assets.IsOk());
    const TResult<FAssetEntry> File = (*Assets)->Resolve("Languages/French", FLocalizationAssetTypes::Language);
    const TResult<FAssetEntry> Screen = (*Assets)->Resolve("UI/Status", FGameUIAssetTypes::Widget);
    REQUIRE(File.IsOk());
    REQUIRE(Screen.IsOk());
    const TResult<FAssetEntry> SourceFile = (*Assets)->Resolve("Languages/English", FLocalizationAssetTypes::Language);
    REQUIRE(SourceFile.IsOk());
    const TResult<FLanguage> English = FLanguageFile::Load(**Assets, SourceFile->Id);
    REQUIRE(English.IsOk());
    CHECK(English->Code == "en");
    CHECK(English->Name == "English");
    const TResult<FLanguage> French = FLanguageFile::Load(**Assets, File->Id);
    REQUIRE(French.IsOk());
    const TResult<FString> Text = (*Assets)->LoadText(Screen->Id, Screen->Type);
    REQUIRE(Text.IsOk());
    const TResult<FWidgetTree> Tree = FWidgetFile::ParseTree(*Text, "Status", FTestRegistries::GetLinked().GetRegistry<MWidgetTypes>());
    REQUIRE(Tree.IsOk());
    const FString Id = FText::MakeId(FWidgetTrees::GetCategory(*Tree, Screen->File), "Field of view {Camera.FieldOfView}");
    CHECK(Tree->Nodes.ContainsByPredicate([](const FWidgetNode& Node)
    {
        return Node.Text == "Field of view {Camera.FieldOfView}";
    }));
    CHECK(French->Texts.ContainsByPredicate([&Id](const FLanguageText& Entry)
    {
        return Entry.Id == Id && !Entry.Text.IsEmpty();
    }));
}

TEST_CASE("Every text of the Sandbox is found, and each of its problems is told")
{
    const MRegistries& Registries = FTestRegistries::GetLinked();
    const FString ContentDirectory = FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content");
    const TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(ContentDirectory, Registries.GetRegistry<MAssetTypes>());
    REQUIRE(Assets.IsOk());
    MJobSystem Jobs(3);
    MProjectTextSearch Search(**Assets, Registries.GetRegistry<MComponentRegistry>(), FPath::Combine(ContentDirectory, "../Source"), Jobs);
    Search.Finish();
    const FProjectTexts& Texts = Search.GetTexts();
    for (const FTextProblem& Problem : Texts.Problems)
    {
        FAIL_CHECK(doctest::String(FString::Format("{}: {}", Problem.Place.ToText(), Problem.Message).GetCStr()));
    }
    const FProjectText* const Crystal = Texts.Find(FText::MakeId("Items.Names", "Moon Crystal"));
    REQUIRE(Crystal != nullptr);
    CHECK(Crystal->Places[0].ToText() == "Crystal: SandboxItem.Title");
    const FProjectText* const Hint = Texts.Find(FText::MakeId("Status", "Field of view {Camera.FieldOfView}"));
    REQUIRE(Hint != nullptr);
    CHECK(Hint->Places[0].ToText() == "Status: Hint");

    // Its French file fits them
    const TResult<FAssetEntry> File = (*Assets)->Resolve("Languages/French", FLocalizationAssetTypes::Language);
    REQUIRE(File.IsOk());
    TResult<FLanguage> French = FLanguageFile::Load(**Assets, File->Id);
    REQUIRE(French.IsOk());
    CHECK(FLanguageJoin::MoveAlong(Texts, *French).IsEmpty());
    const FLanguageStatus Status = FLanguageJoin::Check(Texts, *French, {}, "en");
    CHECK(Status.Texts[*Texts.Indices.Find(Hint->Id)].State == ETextState::Translated);
    CHECK(Status.Unused.IsEmpty());
}

TEST_CASE("A test bench scene is found by its path, in any case")
{
    const FSandboxScene Scenes[] = {
        FSandboxScene("Lights", "LocalLights", FAssetId()),
        FSandboxScene("Shadows", "CutoutShadow", FAssetId()),
    };
    CHECK(FSandboxSceneList::FindByPath(Scenes, "Shadows/CutoutShadow") == 1);
    CHECK(FSandboxSceneList::FindByPath(Scenes, "lights/locallights") == 0);
    CHECK(FSandboxSceneList::FindByPath(Scenes, "CutoutShadow") == IndexNone);
    CHECK(FSandboxSceneList::FindByPath(Scenes, "Lights/CutoutShadow") == IndexNone);
    CHECK(FSandboxSceneList::GetPath(Scenes[0]) == "Lights/LocalLights");
}

TEST_CASE("Every test bench scene sits at Scenes/<Feature>/<Name>.asset, and no two share a path")
{
    const FString ScenesDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../../Content/Scenes"));
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ScenesDirectory, true);
    REQUIRE(Files.IsOk());
    TArray<FString> Paths;
    for (const FString& File : Files.GetValue())
    {
        INFO(doctest::String(File.GetCStr()));
        CHECK(FAssetFile::LoadMetaOf(File).Type == "Scene");
        const FString FeatureFolder = FPath::GetDirectory(File);
        CHECK(FPath::Normalize(FPath::GetDirectory(FeatureFolder)) == ScenesDirectory);
        const FString Path = FString::Format("{}/{}", FPath::GetFileName(FeatureFolder), FPath::GetBaseFileName(File)).ToLower();
        CHECK_FALSE(Paths.Contains(Path));
        Paths.Add(Path);
    }
    CHECK(Paths.Num() > 20);
}

TEST_CASE("The scene benchmarks' report shows each scene's change from an earlier run")
{
    const auto MakeResult = [](FStringView Scene, double FrameMs, FStringView Failure = "")
    {
        FSceneBenchmark Result;
        Result.Scene = FString(Scene);
        Result.Failure = FString(Failure);
        Result.Report.AverageFps = FrameMs > 0.0 ? 1000.0 / FrameMs : 0.0;
        Result.Report.Times[static_cast<int32>(EBenchmarkPhase::Frame)].Average = FrameMs;
        return Result;
    };
    const FSceneBenchmark Earlier[] = {MakeResult("Lights/LocalLights", 2.0), MakeResult("Shadows/CutoutShadow", 0.5, "exit code 1")};
    const FSceneBenchmark Results[] = {
        MakeResult("Lights/LocalLights", 2.5),
        MakeResult("Shadows/CutoutShadow", 1.0),
        MakeResult("Shadows/Fence", 0.0, "assets still loading after 60 s"),
    };
    CHECK(FSceneBenchmarkReport::FindEarlier(Results[0], Earlier) == &Earlier[0]);
    CHECK(FSceneBenchmarkReport::FindEarlier(Results[1], Earlier) == nullptr);

    const FString Markdown = FSceneBenchmarkReport::WriteMarkdown(Results, Earlier, "Test run.");
    CHECK(Markdown.Contains("| Lights/LocalLights | 400.0 |"));
    CHECK(Markdown.Contains("| +25.0% |"));
    CHECK(Markdown.Contains("| Shadows/Fence | failed: assets still loading after 60 s |"));
    const TArray<FString> Changes = FSceneBenchmarkReport::WriteChanges(Results, Earlier);
    REQUIRE(Changes.Num() == 1);
    CHECK(Changes[0] == "Lights/LocalLights: 2.00 ms before, 2.50 ms now, +25.0%");
    CHECK(FSceneBenchmarkReport::GetFileName("Shadows/Fence") == "Shadows.Fence.toml");
}

TEST_CASE("A scene's report is read from what the benchmark writes, and fails when its assets never loaded")
{
    MBenchmark Benchmark(1, 0);
    Benchmark.AddPhase(EBenchmarkPhase::Frame, 4'000'000);
    Benchmark.EndFrame(7, 2, false);
    Benchmark.AddNote("Scene", "Lights/LocalLights");
    FBenchmarkReport Report = Benchmark.GetReport("SandboxGame", "Development");
    const FString Folder = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("SandboxTests-{}", FGuid::NewGuid()));
    REQUIRE(FFileSystem::CreateDirectories(Folder).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Folder, "Lights.LocalLights.toml"), MBenchmark::WriteReport(Report)).IsOk());
    Report.bAssetsLoaded = false;
    Report.Notes[0].Value = "Shadows/Fence";
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Folder, "Shadows.Fence.toml"), MBenchmark::WriteReport(Report)).IsOk());

    const TArray<FSceneBenchmark> Results = FSceneBenchmarkReport::ReadFolder(Folder);
    (void)FFileSystem::DeleteDirectoryRecursively(Folder);
    REQUIRE(Results.Num() == 2);
    const int32 Lights = Results[0].Scene == "Lights/LocalLights" ? 0 : 1;
    CHECK(Results[Lights].Failure.IsEmpty());
    CHECK(Results[Lights].Report.MostEntities == 7);
    CHECK(Results[Lights].Report.MostSounds == 2);
    CHECK(FSceneBenchmarkReport::GetFrameMs(Results[Lights]) == doctest::Approx(4.0));
    CHECK(Results[1 - Lights].Scene == "Shadows/Fence");
    CHECK_FALSE(Results[1 - Lights].Failure.IsEmpty());
}
