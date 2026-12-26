#include "Application/Benchmark/Objects/MBenchmark.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Authoring/ContentChecks/Libraries/LPhysics3DContentCheckLibrary.h"
#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"
#include "Authoring/Texts/Objects/MProjectTextSearch.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Sandbox/Benchmarks/Libraries/LSceneBenchmarkReportLibrary.h"
#include "Sandbox/SceneMenu/Libraries/LSandboxSceneListLibrary.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

TEST_CASE("Every mesh of the Sandbox content works in the physics")
{
    const MComponentRegistry& Types = FTestRegistries::GetLinked().GetRegistry<MComponentRegistry>();
    MJobSystem Jobs(3);
    const FString ContentDirectory = LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), "../../Content");
    const TResult<int32> Checked = LPhysics3DContentCheckLibrary::CheckFolder(ContentDirectory, FTestRegistries::GetLinked().GetRegistry<MAssetTypeRegistry>(), Types, &Jobs);
    INFO(doctest::String(Checked.IsOk() ? "" : Checked.GetError().Message.GetCStr()));
    REQUIRE(Checked.IsOk());

    // The light reference's meshes; no collider names a height map
    CHECK(Checked.GetValue() > 0);
}

TEST_CASE("The Sandbox has a name for its own language, and the words of the status screen in French")
{
    const FString ContentDirectory = LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), "../../Content");
    const TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(ContentDirectory, FTestRegistries::GetLinked().GetRegistry<MAssetTypeRegistry>());
    REQUIRE(Assets.IsOk());
    const TResult<FAssetEntry> File = (*Assets)->Resolve("Languages/French", FLocalizationAssetTypes::Language);
    const TResult<FAssetEntry> Screen = (*Assets)->Resolve("UI/Status", FGameUIAssetTypes::Widget);
    REQUIRE(File.IsOk());
    REQUIRE(Screen.IsOk());
    const TResult<FAssetEntry> SourceFile = (*Assets)->Resolve("Languages/English", FLocalizationAssetTypes::Language);
    REQUIRE(SourceFile.IsOk());
    const TResult<FLanguage> English = LLanguageFileLibrary::Load(**Assets, SourceFile->Id);
    REQUIRE(English.IsOk());
    CHECK(English->Code == "en");
    CHECK(English->Name == "English");
    const TResult<FLanguage> French = LLanguageFileLibrary::Load(**Assets, File->Id);
    REQUIRE(French.IsOk());
    const TResult<FString> Text = (*Assets)->LoadText(Screen->Id, Screen->Type);
    REQUIRE(Text.IsOk());
    const TResult<FWidgetTree> Tree = LWidgetFileLibrary::ParseTree(*Text, "Status", FTestRegistries::GetLinked().GetRegistry<MWidgetTypeRegistry>());
    REQUIRE(Tree.IsOk());
    const FString Id = FText::MakeId(LWidgetTreesLibrary::GetCategory(*Tree, Screen->File), "Field of view {Camera.FieldOfView}");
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
    const FString ContentDirectory = LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), "../../Content");
    const TResult<TUniquePtr<MAssetRegistry>> Assets = MAssetRegistry::Create(ContentDirectory, Registries.GetRegistry<MAssetTypeRegistry>());
    REQUIRE(Assets.IsOk());
    MJobSystem Jobs(3);
    MProjectTextSearch Search(**Assets, Registries.GetRegistry<MComponentRegistry>(), LPathLibrary::Combine(ContentDirectory, "../Source"), Jobs);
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
    TResult<FLanguage> French = LLanguageFileLibrary::Load(**Assets, File->Id);
    REQUIRE(French.IsOk());
    CHECK(LLanguageJoinLibrary::MoveAlong(Texts, *French).IsEmpty());
    const FLanguageStatus Status = LLanguageJoinLibrary::Check(Texts, *French, {}, "en");
    CHECK(Status.Texts[*Texts.Indices.Find(Hint->Id)].State == ETextState::Translated);
    CHECK(Status.Unused.IsEmpty());
}

TEST_CASE("A test bench scene is found by its path, in any case")
{
    const FSandboxScene Scenes[] = {
        FSandboxScene("Lights", "LocalLights", FAssetId()),
        FSandboxScene("Shadows", "CutoutShadow", FAssetId()),
    };
    CHECK(LSandboxSceneListLibrary::FindByPath(Scenes, "Shadows/CutoutShadow") == 1);
    CHECK(LSandboxSceneListLibrary::FindByPath(Scenes, "lights/locallights") == 0);
    CHECK(LSandboxSceneListLibrary::FindByPath(Scenes, "CutoutShadow") == IndexNone);
    CHECK(LSandboxSceneListLibrary::FindByPath(Scenes, "Lights/CutoutShadow") == IndexNone);
    CHECK(LSandboxSceneListLibrary::GetPath(Scenes[0]) == "Lights/LocalLights");
}

TEST_CASE("Every test bench scene sits at Scenes/<Feature>/<Name>.asset, and no two share a path")
{
    const FString ScenesDirectory = LPathLibrary::Normalize(LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), "../../Content/Scenes"));
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(ScenesDirectory, true);
    REQUIRE(Files.IsOk());
    TArray<FString> Paths;
    for (const FString& File : Files.GetValue())
    {
        INFO(doctest::String(File.GetCStr()));
        CHECK(LAssetFileLibrary::LoadMetaOf(File).Type == "Scene");
        const FString FeatureFolder = LPathLibrary::GetDirectory(File);
        CHECK(LPathLibrary::Normalize(LPathLibrary::GetDirectory(FeatureFolder)) == ScenesDirectory);
        const FString Path = FString::Format("{}/{}", LPathLibrary::GetFileName(FeatureFolder), LPathLibrary::GetBaseFileName(File)).ToLower();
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
    CHECK(LSceneBenchmarkReportLibrary::FindEarlier(Results[0], Earlier) == &Earlier[0]);
    CHECK(LSceneBenchmarkReportLibrary::FindEarlier(Results[1], Earlier) == nullptr);

    const FString Markdown = LSceneBenchmarkReportLibrary::WriteMarkdown(Results, Earlier, "Test run.");
    CHECK(Markdown.Contains("| Lights/LocalLights | 400.0 |"));
    CHECK(Markdown.Contains("| +25.0% |"));
    CHECK(Markdown.Contains("| Shadows/Fence | failed: assets still loading after 60 s |"));
    const TArray<FString> Changes = LSceneBenchmarkReportLibrary::WriteChanges(Results, Earlier);
    REQUIRE(Changes.Num() == 1);
    CHECK(Changes[0] == "Lights/LocalLights: 2.00 ms before, 2.50 ms now, +25.0%");
    CHECK(LSceneBenchmarkReportLibrary::GetFileName("Shadows/Fence") == "Shadows.Fence.toml");
}

TEST_CASE("A scene's report is read from what the benchmark writes, and fails when its assets never loaded")
{
    MBenchmark Benchmark(1, 0);
    Benchmark.AddPhase(EBenchmarkPhase::Frame, 4'000'000);
    Benchmark.EndFrame(7, 2, false);
    Benchmark.AddNote("Scene", "Lights/LocalLights");
    FBenchmarkReport Report = Benchmark.GetReport("SandboxGame", "Development");
    const FString Folder = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("SandboxTests-{}", FGuid::NewGuid()));
    REQUIRE(LFileSystemLibrary::CreateDirectories(Folder).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Folder, "Lights.LocalLights.toml"), MBenchmark::WriteReport(Report)).IsOk());
    Report.bAssetsLoaded = false;
    Report.Notes[0].Value = "Shadows/Fence";
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Folder, "Shadows.Fence.toml"), MBenchmark::WriteReport(Report)).IsOk());

    const TArray<FSceneBenchmark> Results = LSceneBenchmarkReportLibrary::ReadFolder(Folder);
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Folder);
    REQUIRE(Results.Num() == 2);
    const int32 Lights = Results[0].Scene == "Lights/LocalLights" ? 0 : 1;
    CHECK(Results[Lights].Failure.IsEmpty());
    CHECK(Results[Lights].Report.MostEntities == 7);
    CHECK(Results[Lights].Report.MostSounds == 2);
    CHECK(LSceneBenchmarkReportLibrary::GetFrameMs(Results[Lights]) == doctest::Approx(4.0));
    CHECK(Results[1 - Lights].Scene == "Shadows/Fence");
    CHECK_FALSE(Results[1 - Lights].Failure.IsEmpty());
}
