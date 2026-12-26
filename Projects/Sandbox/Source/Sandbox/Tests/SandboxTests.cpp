#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Authoring/ContentChecks/Libraries/LPhysics3DContentCheckLibrary.h"
#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"
#include "Authoring/Texts/Objects/MProjectTextSearch.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Types/FTestRegistries.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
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
