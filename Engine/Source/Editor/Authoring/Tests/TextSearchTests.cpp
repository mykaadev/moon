#include "Authoring/Texts/Libraries/LTextCommandsLibrary.h"
#include "Authoring/Texts/Objects/MProjectTextSearch.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "MAuthoringTestProject.h"
#include "TextSearchTestTypes.h"

#if defined(_WIN32)
#include <cstdio>
#include <share.h>
#endif

// A project with code, and with types that hold texts
class MTextSearchTest final
{
public: // Functions
    explicit MTextSearchTest(int32 Workers = 2)
        : Jobs(Workers)
    {
        Kinds.Register<FTextTestAct, FTextTestSay>("Say");
        Project.Types.Register<CTextTestSignComponent>();
        Project.Types.RegisterStruct<FTextTestItem>();
        FLocalizationAssetTypes::Register(Project.AssetTypes);

        // A type whose tables only its module knows, as widgets are
        FAssetTypeDesc Screen;
        Screen.Name = FName("TestScreen");
        Screen.bTextReferences = true;
        Screen.GetTables = [](const FTomlNode& Root, FStringView File) -> TResult<TArray<FAssetTable>>
        {
            FAssetTable Table;
            Table.Name = "Hint";
            Table.Table = Root["Line"];
            Table.Struct = &LReflectionLibrary::GetStruct<FTextTestLine>();
            Table.Category = Root["Category"].GetString().Get(LPathLibrary::GetBaseFileName(File));
            Table.MainProperty = "Words";
            return TArray<FAssetTable>({Table});
        };
        Project.AssetTypes.Register(Screen);
    }

    /** Writes the asset Path of Content */
    void Write(FStringView Path, FStringView Type, FStringView Text)
    {
        const FString File = LPathLibrary::Combine(Project.Content, FString::Format("{}.asset", Path));
        (void)LFileSystemLibrary::DeleteFile(File);
        (void)MAuthoringTestProject::WriteAsset(File, Type, Text);
        REQUIRE(Project.Registry->Rescan().IsOk());
    }

    /** Writes the code file Path of Source */
    void WriteCode(FStringView Path, FStringView Text)
    {
        const FString File = LPathLibrary::Combine(Source, Path);
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(File)).IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(File, Text).IsOk());
    }

    /** The places of the text that Id names, in the order of the files; empty when the project does not have it */
    [[nodiscard]] static FString GetPlaces(const FProjectTexts& Texts, const FString& Id)
    {
        TArray<FString> Places;
        if (const FProjectText* const Text = Texts.Find(Id))
        {
            for (const FTextPlace& Place : Text->Places)
            {
                Places.Add(Place.ToText());
            }
        }
        return FString::Join(Places, "; ");
    }

    /** Finds the texts of the project as it is now */
    const FProjectTexts& Find()
    {
        Search.Refresh();
        Search.Finish();
        return Search.GetTexts();
    }

    MKindRegistry Kinds;
    MAuthoringTestProject Project;
    MJobSystem Jobs;
    FString Source = LPathLibrary::Combine(Project.Directory, "Source");
    MProjectTextSearch Search = MProjectTextSearch(*Project.Registry, Project.Types, Source, Jobs);
};

TEST_CASE("The texts of a data asset are found in structs, lists and values of any type")
{
    MTextSearchTest Test;
    Test.Write("Items/Crystal", "Data",
        "[TextTestItem]\nTitle = \"Moon Crystal\"\nOtherNames = [\"Gem\", \"\", \"Moon Crystal\"]\nCode = \"crystal\"\n"
        "OnUse = [{ Type = \"Say\", Words = \"It glows\" }, { Type = \"Say\" }]\n\n"
        "[[TextTestItem.Lines]]\nWords = \"Take it\"\nSpeaker = \"Ana\"\n");
    const FProjectTexts& Texts = Test.Find();
    CHECK(Texts.Problems.IsEmpty());
    CHECK(Texts.Unknown.IsEmpty());
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Items.Names", "Moon Crystal")) == "Crystal: TextTestItem.Title; Crystal: TextTestItem.OtherNames[2]");
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Items.Names", "Gem")) == "Crystal: TextTestItem.OtherNames[0]");
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Talk", "Take it")) == "Crystal: TextTestItem.Lines[0].Words");
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Talk.Say", "It glows")) == "Crystal: TextTestItem.OnUse[0].Words");

    // What only C++ gives: the component and the act of any type
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Signs", "Keep out")) == "C++: TextTestSign.Words");
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Talk.Say", "Hello")) == "C++: TextTestSay.Words");
    CHECK(Texts.Texts.Num() == 6);
    CHECK(Texts.Types.Contains("TextTestItem"));

    // By category, as a tree
    CHECK(Texts.Texts[0].Category == "Items.Names");
    CHECK(Texts.Texts.Last().Category == "Talk.Say");
    const FProjectText& Crystal = *Texts.Find(FText::MakeId("Items.Names", "Moon Crystal"));
    CHECK(Crystal.Source == "Moon Crystal");
    CHECK(Test.Project.Registry->FindAsset(Crystal.Places[0].Asset) != nullptr);
    CHECK(LPathLibrary::GetFileName(Crystal.Places[0].File) == "Crystal.asset");
}

TEST_CASE("The texts of entities are found, of a prefab instance only what it changes")
{
    MTextSearchTest Test;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const FEntity Board = MAuthoringTestProject::AddSprite(*Source, "Board", MAuthoringTestProject::Gray);
    Board.AddComponent<CTextTestSignComponent>().Words = "Mind the gap";
    const FEntity Plate = MAuthoringTestProject::AddSprite(*Source, "Plate", MAuthoringTestProject::Gray);
    Plate.AddComponent<CTextTestSignComponent>().Back.Words = "Made on the moon";
    REQUIRE(Plate.SetParent(Board));
    (void)Test.Project.WritePrefab("Board", *Source);
    Test.Project.ReadContentAgain();
    const FEntity Placed = Test.Project.Place("Board");
    const FEntity Same = Test.Project.Place("Board");
    const FString Path = Plate.GetId().ToString();
    const FEntityId Member = SPrefabLibrarySubsystem::GetInstanceId(Placed.GetId(), Path);
    Test.Project.World->FindById(Member).EditComponent<CTextTestSignComponent>().Back.Words = "Made on Mars";
    REQUIRE(Test.Project.Run("scene.saveAs Arena").IsOk());

    const FProjectTexts& Texts = Test.Find();
    CHECK(Texts.Problems.IsEmpty());
    const auto GetName = [](FStringView Name, FEntityId Id)
    {
        return FString::Format("{} ({})", Name, Id.ToString().Left(8));
    };
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Signs", "Mind the gap")) == FString::Format("Board: {}: TextTestSign.Words", GetName("Board", Board.GetId())));
    CHECK(MTextSearchTest::GetPlaces(Texts, FText::MakeId("Talk", "Made on the moon")) == FString::Format("Board: {}: TextTestSign.Back.Words", GetName("Plate", Plate.GetId())));
    const FProjectText* const Changed = Texts.Find(FText::MakeId("Talk", "Made on Mars"));
    REQUIRE(Changed != nullptr);
    REQUIRE(Changed->Places.Num() == 1);
    CHECK(Changed->Places[0].Entity == Member);
    CHECK(Changed->Places[0].Owner == "Arena");
    CHECK(Changed->Places[0].Property == "TextTestSign.Back.Words");
    CHECK(Same.IsValid());
}

#if defined(_WIN32)
#endif

TEST_CASE("The check of translations names what it cannot check, and counts only what players see")
{
    MTextSearchTest Test;
    Test.WriteCode("Game/Game.cpp", "MTEXT(\"Menu.Won\", \"You won\")");
    Test.Write("Languages/French", "Language", FString::Format("[Language]\nCode = \"fr\"\n\n[Texts.\"Hud.Won\"]\nSource = \"You won\"\nText = \"Gagne\"\nPlace = \"Game.cpp\"\n\n"
        "[Texts.\"{}\"]\nText = \"Entree interdite\"\n\n[Texts.\"{}\"]\nText = \"Bonjour\"\n", FText::MakeId("Signs", "Keep out"), FText::MakeId("Talk.Say", "Hello")));
    MCommandRegistry Commands;
    FAuthoringCommandContext Context;
    Context.Assets = Test.Project.Registry.Get();
    Context.Types = &Test.Project.Types;
    Context.ProjectFile = LPathLibrary::Combine(Test.Project.Directory, "Game.project");
    LTextCommandsLibrary::Register(Commands, Context);
    const auto Run = [&Commands](FStringView Line)
    {
        const TResult<FCommandResult> Result = Commands.RunLine(Line, EChangeSource::Tool);
        return Result.IsOk() ? Result->Message : "Failed: " + Result.GetError().Message;
    };

    // The key has a new category, and the file still has the old one
    const FString Moved = Run("text.check --strict");
    CHECK(Moved.StartsWith("Failed: "));
    CHECK(Moved.Contains("fr (fr): 2 of 3 translated, 66 %."));
    CHECK(Moved.Contains("Missing: Menu \"You won\" in Game.cpp"));
    CHECK(Moved.Contains("Moved: Hud.Won is Menu.Won now. Write its translation under the new id"));
    CHECK_FALSE(Moved.Contains("Unused"));
    Test.WriteCode("Game/Game.cpp", "MTEXT(\"Hud.Won\", \"You won\")");
    CHECK(Run("text.check --strict").Contains("3 of 3 translated, 100 %."));

    // Words whose type no module has, one line for each value
    Test.Write("Items/Other", "Data", "[Gone]\nTitle = \"Lost\"\nMore = \"Words\"\n\n[[Gone.Lines]]\nWords = \"Deep\"\n\n[TextTestItem]\nOnUse = [{ Type = \"Sing\", Words = \"La\" }]\n");
    const FString Unknown = Run("text.check --strict");
    CHECK(Unknown.StartsWith("Failed: "));
    CHECK(Unknown.Contains("  Other: Gone: No module has this type now"));
    CHECK(Unknown.Contains("  Other: TextTestItem.OnUse[0]: No module has this type now"));
    CHECK_FALSE(Unknown.Contains("Gone.Lines"));
    Test.Write("Items/Other", "Data", "[TextTestItem]\n");
    CHECK_FALSE(Run("text.check --strict").StartsWith("Failed: "));

    // The files of entities are named by their id, so a damaged one is told by its path
    (void)Test.Project.Place("Rock");
    REQUIRE(Test.Project.Run("scene.saveAs Arena").IsOk());
    const FString Folder = MAuthoringTestProject::GetEntities(Test.Project.Document->GetSceneFile());
    const TResult<TArray<FString>> Files = LSceneLibrary::FindEntityFiles(Folder);
    REQUIRE(Files.IsOk());
    REQUIRE_FALSE(Files->IsEmpty());
    REQUIRE(LFileSystemLibrary::WriteTextFile((*Files)[0], "<<<<<<< ours\n").IsOk());
    const FString Damaged = Run("text.check --strict");
    CHECK(Damaged.StartsWith("Failed: "));
    CHECK(Damaged.Contains(FString::Format("  {}: ", (*Files)[0])));
}
