#include "Jobs/MJobSystem.h"
#include "Localization/FLocalizationAssetTypes.h"
#include "MAuthoringTestProject.h"
#include "Modules/MKindRegistry.h"
#include "TextSearchTestTypes.h"
#include "Texts/MProjectTextSearch.h"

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
        Project.Types.Register<FTextTestSignComponent>();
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
            Table.Struct = &FReflection::GetStruct<FTextTestLine>();
            Table.Category = Root["Category"].GetString().Get(FPath::GetBaseFileName(File));
            Table.MainProperty = "Words";
            return TArray<FAssetTable>({Table});
        };
        Project.AssetTypes.Register(Screen);
    }

    /** Writes the asset Path of Content */
    void Write(FStringView Path, FStringView Type, FStringView Text)
    {
        const FString File = FPath::Combine(Project.Content, FString::Format("{}.asset", Path));
        (void)FFileSystem::DeleteFile(File);
        (void)MAuthoringTestProject::WriteAsset(File, Type, Text);
        REQUIRE(Project.Registry->Rescan().IsOk());
    }

    /** Writes the code file Path of Source */
    void WriteCode(FStringView Path, FStringView Text)
    {
        const FString File = FPath::Combine(Source, Path);
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(File)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(File, Text).IsOk());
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
    FString Source = FPath::Combine(Project.Directory, "Source");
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
    CHECK(FPath::GetFileName(Crystal.Places[0].File) == "Crystal.asset");
}

TEST_CASE("The texts of entities are found, of a prefab instance only what it changes")
{
    MTextSearchTest Test;
    const TUniquePtr<MWorld> Source = MWorld::Create();
    const MEntity Board = MAuthoringTestProject::AddSprite(*Source, "Board", MAuthoringTestProject::Gray);
    Board.AddComponent<FTextTestSignComponent>().Words = "Mind the gap";
    const MEntity Plate = MAuthoringTestProject::AddSprite(*Source, "Plate", MAuthoringTestProject::Gray);
    Plate.AddComponent<FTextTestSignComponent>().Back.Words = "Made on the moon";
    REQUIRE(Plate.SetParent(Board));
    (void)Test.Project.WritePrefab("Board", *Source);
    Test.Project.ReadContentAgain();
    const MEntity Placed = Test.Project.Place("Board");
    const MEntity Same = Test.Project.Place("Board");
    const FString Path = Plate.GetId().ToString();
    const FEntityId Member = MPrefabLibrary::GetInstanceId(Placed.GetId(), Path);
    Test.Project.World->FindById(Member).EditComponent<FTextTestSignComponent>().Back.Words = "Made on Mars";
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

TEST_CASE("The type of an asset can say where its texts are and what their category is")
{
    MTextSearchTest Test;
    Test.Write("UI/Status", "TestScreen", "Category = \"Screens\"\n\n[Line]\nWords = \"Press E\"\nSpeaker = \"Nobody\"\n");
    CHECK(MTextSearchTest::GetPlaces(Test.Find(), FText::MakeId("Screens", "Press E")) == "Status: Hint");
}

TEST_CASE("The texts of code are found in every module, but not in its tests")
{
    MTextSearchTest Test;
    Test.WriteCode("Game/Private/Round.cpp", "\nMTEXT(\"Hud.Won\", \"You won\")");
    Test.WriteCode("Game/Public/Round.h", "MTEXT(\"Hud.Won\", \"You won\")");
    Test.WriteCode("Game/Tests/RoundTests.cpp", "MTEXT(\"Hud.Test\", \"No\")");
    Test.WriteCode("Extra/Private/Tests/Exam.cpp", "MTEXT(\"Hud.Exam\", \"Exam {Name\")");
    Test.WriteCode("Game/Private/Notes.txt", "MTEXT(\"Hud.Notes\", \"No\")");
    const FProjectTexts& Texts = Test.Find();
    CHECK(MTextSearchTest::GetPlaces(Texts, "Hud.Won") == "Round.cpp; Round.h");
    REQUIRE(Texts.Find("Hud.Won") != nullptr);
    CHECK(Texts.Find("Hud.Won")->Key == "Hud.Won");
    CHECK(Texts.Find("Hud.Won")->Places[0].Line == 2);
    CHECK(Texts.Find("Hud.Test") == nullptr);
    CHECK(Texts.Find("Hud.Notes") == nullptr);

    // The words themselves can have a mistake
    REQUIRE(Texts.Problems.Num() == 1);
    CHECK(Texts.Problems[0].Place.ToText() == "Exam.cpp");
    CHECK_FALSE(Texts.Problems[0].bUnread);
}

TEST_CASE("One key with two texts is a problem that names both places")
{
    MTextSearchTest Test;
    Test.WriteCode("Game/A.cpp", "\n\nMTEXT(\"Hud.Won\", \"You won\")");
    Test.WriteCode("Game/B.cpp", "MTEXT(\"Hud.Won\", \"You win\")");
    const FProjectTexts& Texts = Test.Find();
    REQUIRE(Texts.Problems.Num() == 1);
    CHECK(Texts.Problems[0].Message.Contains("Hud.Won"));
    CHECK(Texts.Problems[0].Message.Contains("A.cpp, line 3"));
    CHECK(Texts.Problems[0].Place.Owner == "B.cpp");
    CHECK(Texts.Problems[0].Place.Line == 1);
}

TEST_CASE("Damaged files and types that nothing knows are told")
{
    MTextSearchTest Test;
    Test.Write("Items/Broken", "Data", "[TextTestItem\n");
    Test.Write("Items/Song", "TestSong", "[Song]\nTitle = \"Lost\"\n");
    Test.Write("Items/Other", "Data", "[Gone]\nTitle = \"Lost\"\n\n[TextTestItem]\nOnUse = [{ Type = \"Sing\", Words = \"La\" }]\nRemoved = \"Old\"\n");
    const FProjectTexts& Texts = Test.Find();
    REQUIRE(Texts.Problems.Num() == 2);
    CHECK(Texts.Problems[0].bUnread);
    CHECK(Texts.Problems[0].Place.Owner == "Broken");
    CHECK(Texts.Problems[1].bUnread);
    CHECK(Texts.Problems[1].Place.Owner == "Song");
    CHECK(Texts.Problems[1].Message.Contains("TestSong"));
    TArray<FString> Unknown;
    for (const FUnknownText& Each : Texts.Unknown)
    {
        Unknown.Add(FString::Format("{} = {}", Each.Place.ToText(), Each.Words));
    }
    Unknown.Sort();
    CHECK(FString::Join(Unknown, "; ") == "Other: Gone.Title = Lost; Other: TextTestItem.OnUse[0].Type = Sing; Other: TextTestItem.OnUse[0].Words = La");
}

TEST_CASE("A search reads only the files that changed, and counts only when the texts changed")
{
    MTextSearchTest Test;
    Test.Write("Items/A", "Data", "[TextTestItem]\nTitle = \"A\"\n");
    Test.Write("Items/B", "Data", "[TextTestItem]\nTitle = \"B\"\n");
    Test.WriteCode("Game/Game.cpp", "MTEXT(\"Hud.Won\", \"You won\")");
    CHECK(Test.Search.IsBusy());
    CHECK(Test.Search.GetTexts().Texts.IsEmpty());
    (void)Test.Find();
    const int32 First = Test.Search.GetReadCount();
    CHECK(First >= 3);
    CHECK_FALSE(Test.Search.IsBusy());
    CHECK(Test.Search.GetChangeCount() == 1);

    // Nothing changed, then one file did without its texts, then with them, and one is gone
    (void)Test.Find();
    CHECK(Test.Search.GetReadCount() == First);
    CHECK(Test.Search.GetChangeCount() == 1);
    REQUIRE(FAssetFile::SaveData(FPath::Combine(Test.Project.Content, "Items/B.asset"), "[TextTestItem]\nTitle = \"B\"\nCode = \"b\"\n").IsOk());
    (void)Test.Find();
    CHECK(Test.Search.GetReadCount() == First + 1);
    CHECK(Test.Search.GetChangeCount() == 1);
    Test.Write("Items/A", "Data", "[TextTestItem]\nTitle = \"Another\"\n");
    CHECK(Test.Find().Find(FText::MakeId("Items.Names", "Another")) != nullptr);
    CHECK(Test.Search.GetTexts().Find(FText::MakeId("Items.Names", "A")) == nullptr);
    CHECK(Test.Search.GetReadCount() == First + 2);
    CHECK(Test.Search.GetChangeCount() == 2);
    REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Test.Source, "Game/Game.cpp")).IsOk());
    CHECK(Test.Find().Find("Hud.Won") == nullptr);
    CHECK(Test.Search.GetTexts().Find(FText::MakeId("Items.Names", "B")) != nullptr);
    CHECK(Test.Search.GetReadCount() == First + 2);
    CHECK(Test.Search.GetChangeCount() == 3);
}

#if defined(_WIN32)
TEST_CASE("A file that another program held is read by the next search, without a change")
{
    MTextSearchTest Test;
    Test.WriteCode("Game/Game.cpp", "MTEXT(\"Hud.Won\", \"You won\")");
    std::FILE* const Holder = _fsopen(FPath::Combine(Test.Source, "Game/Game.cpp").GetCStr(), "rb", _SH_DENYRW);
    REQUIRE(Holder != nullptr);
    REQUIRE(Test.Find().Problems.Num() == 1);
    CHECK(Test.Search.GetTexts().Problems[0].bUnread);
    CHECK(Test.Search.GetTexts().Find("Hud.Won") == nullptr);
    std::fclose(Holder);
    CHECK(Test.Find().Problems.IsEmpty());
    CHECK(Test.Search.GetTexts().Find("Hud.Won") != nullptr);
}
#endif

TEST_CASE("A search with many files and without workers finds the same")
{
    MTextSearchTest Alone(0);
    MTextSearchTest Many(3);
    for (int32 Index = 0; Index < 150; ++Index)
    {
        const FString Code = FString::Format("MTEXT(\"Hud.Number{}\", \"Number {}\")", Index, Index);
        Alone.WriteCode(FString::Format("Game/File{}.cpp", Index), Code);
        Many.WriteCode(FString::Format("Game/File{}.cpp", Index), Code);
    }
    int32 Updates = 0;
    while (Alone.Search.IsBusy())
    {
        Alone.Search.Update();
        ++Updates;
    }
    CHECK(Updates > 3);
    const FProjectTexts& Found = Many.Find();
    REQUIRE(Found.Texts.Num() == Alone.Search.GetTexts().Texts.Num());
    for (int32 Index = 0; Index < Found.Texts.Num(); ++Index)
    {
        CHECK(Found.Texts[Index].Id == Alone.Search.GetTexts().Texts[Index].Id);
    }
}
