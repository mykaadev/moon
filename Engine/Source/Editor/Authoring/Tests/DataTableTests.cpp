#include "AssetValueTestTypes.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Authoring/AssetImport/Libraries/LAssetImporterLibrary.h"
#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"
#include "MAuthoringTestProject.h"

/** A project with the ores Iron, Gold and Ice in the folder Rules/Ores */
static TArray<FAssetId> WriteOres(MAuthoringTestProject& Project)
{
    Project.Types.RegisterStruct<FTestRoute>();
    TArray<FAssetId> Ids;
    for (const FStringView Name : {"Gold", "Ice", "Iron"})
    {
        Ids.Add(MAuthoringTestProject::WriteAsset(
            LPathLibrary::Combine(Project.Content, FString::Format("Rules/Ores/{}.asset", Name)), "Data", FString::Format("[TestRoute]\nTitle = \"{}\"\n", Name)));
    }
    REQUIRE(Project.Registry->Rescan().IsOk());
    return Ids;
}

/** Every file in Content with its text, but not those that undo keeps */
static TMap<FString, FString> ReadContent(const MAuthoringTestProject& Project)
{
    TMap<FString, FString> Texts;
    for (const FAssetEntry& Entry : Project.Registry->GetEntries())
    {
        Texts.Add(Project.Registry->GetContentPath(Entry), *LAssetFileLibrary::LoadWhole(Entry.File));
    }
    return Texts;
}

TEST_CASE("A folder becomes a table and files again, each asset keeps its id, and undo gives back every file as it was")
{
    MAuthoringTestProject Project;
    const TArray<FAssetId> Ids = WriteOres(Project);
    const TMap<FString, FString> Before = ReadContent(Project);
    REQUIRE(Project.Run("table.make --folder=Content/Rules/Ores").IsOk());
    const auto IsRow = [&Project](FAssetId Id)
    {
        const FAssetEntry* const Entry = Project.Registry->FindAsset(Id);
        return Entry != nullptr && Project.Registry->FindTable(*Entry) != nullptr;
    };
    const auto Undo = [&Project]
    {
        const TResult<FCommandResult> Undone = Project.Run("asset.undo");
        const FString Error = Undone.IsError() ? Undone.GetError().Message : FString();
        REQUIRE_MESSAGE(Undone.IsOk(), doctest::String(Error.GetCStr()));
    };
    for (const FAssetId Id : Ids)
    {
        CHECK(IsRow(Id));
    }
    const TMap<FString, FString> Table = ReadContent(Project);

    // What does not fit stays out
    (void)MAuthoringTestProject::WriteAsset(LPathLibrary::Combine(Project.Content, "Other.asset"), "Data", "[TestOther]\n");
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(Project.Run("asset.move Other --folder=Content/Rules/Ores").IsError());
    REQUIRE(Project.Run("asset.delete Other").IsOk());

    // A deleted row comes back between the same two
    REQUIRE(Project.Run("asset.delete Ice").IsOk());
    CHECK(Project.Registry->FindAsset(Ids[1]) == nullptr);
    Undo();
    CHECK(ReadContent(Project) == Table);

    REQUIRE(Project.Run("table.split Ores").IsOk());
    CHECK_FALSE(IsRow(Ids[0]));
    Undo();
    CHECK(ReadContent(Project) == Table);
    Undo();
    Undo();
    REQUIRE(LFileSystemLibrary::DeleteFile(LPathLibrary::Combine(Project.Content, "Other.asset")).IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(ReadContent(Project) == Before);
}

TEST_CASE("Rows from a spreadsheet change those of the same name and add the others, or change nothing")
{
    MAuthoringTestProject Project;
    const TArray<FAssetId> Ids = WriteOres(Project);
    REQUIRE(Project.Run("table.make --folder=Content/Rules/Ores").IsOk());
    const auto Paste = [&Project](FStringView Text)
    {
        return Project.Commands.Run("table.paste", FCommandArguments().SetArgument("asset", "Ores").SetArgument("text", Text), EChangeSource::Tool);
    };
    REQUIRE(Paste("Name\tSpeed\nIron\t2.5\nCopper\t4\n").IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(*Project.Registry->LoadText(Ids[2], FAssetsAssetTypes::Data) == "[TestRoute]\nTitle = \"Iron\"\nSpeed = 2.5\n");
    CHECK(Project.Registry->Resolve("Rules/Ores/Copper").IsOk());

    // One bad cell, and no row changes
    const TMap<FString, FString> Before = ReadContent(Project);
    CHECK(Paste("Name\tSpeed\nIron\t9\nGold\tmuch\n").IsError());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(ReadContent(Project) == Before);
}

TEST_CASE("A row that a crash left both in its table and in a file of its own is only in the table again at the next start")
{
    MAuthoringTestProject Project;
    const TArray<FAssetId> Ids = WriteOres(Project);
    REQUIRE(Project.Run("table.make --folder=Content/Rules/Ores").IsOk());
    const TMap<FString, FString> Before = ReadContent(Project);
    const FString Row = Project.Registry->FindAsset(Ids[1])->File;
    const FString Out = LPathLibrary::Combine(Project.Content, "Ice.asset");
    const FAssetMove Move(Row, Out, EAssetMoveType::File);
    REQUIRE(LAssetChangeFileLibrary::Write(Project.Content, TArrayView<const FAssetMove>(&Move, 1)).IsOk());
    REQUIRE(LAssetFileLibrary::SaveWhole(Out, *LAssetFileLibrary::LoadWhole(Row)).IsOk());
    REQUIRE(LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(ReadContent(Project) == Before);
}
