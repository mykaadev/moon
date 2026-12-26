#include "Authoring/AssetImport/Libraries/LAssetImporterLibrary.h"
#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"
#include "MAuthoringTestProject.h"

/** Writes a data asset at Path in Content; its id */
static FAssetId WriteData(MAuthoringTestProject& Project, FStringView Path)
{
    const FAssetId Id = MAuthoringTestProject::WriteAsset(LPathLibrary::Combine(Project.Content, Path), "Data", "Value = 1\n");
    REQUIRE(Project.Registry->Rescan().IsOk());
    return Id;
}

/** Where the asset Id is in Content, or empty when there is none */
static FString GetPlace(const MAuthoringTestProject& Project, FAssetId Id)
{
    const FAssetEntry* const Entry = Project.Registry->FindAsset(Id);
    return Entry != nullptr ? Project.Registry->GetContentPath(*Entry) : FString();
}

TEST_CASE("A deleted asset comes back with its id, and redo deletes it again")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Data/Speeds.asset");
    REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
    const TResult<FCommandResult> Undone = Project.Run("asset.undo");
    REQUIRE(Undone.IsOk());
    CHECK(Undone->Message == "Undid Delete Speeds.");
    CHECK(GetPlace(Project, Id) == "Data/Speeds.asset");
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
}

TEST_CASE("A move that cannot finish leaves every file where it was")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.asset");
    const FAssetId Second = WriteData(Project, "Second.asset");
    (void)WriteData(Project, "Full/Second.asset");
    CHECK(Project.Run(FString::Format("asset.move {},{} --folder=Full", First.ToString(), Second.ToString())).IsError());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(GetPlace(Project, First) == "First.asset");
    CHECK(GetPlace(Project, Second) == "Second.asset");
    CHECK(Project.History.Done.IsEmpty());
}

/** What a start of a tool does after a crash */
static void Restart(MAuthoringTestProject& Project)
{
    REQUIRE(LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
}

/** Moves Path of Content to Target of Content, as a change under way does */
static void MoveInContent(const MAuthoringTestProject& Project, FStringView Path, FStringView Target)
{
    const FString To = LPathLibrary::Combine(Project.Content, Target);
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(To)).IsOk());
    REQUIRE(LFileSystemLibrary::Move(LPathLibrary::Combine(Project.Content, Path), To).IsOk());
}

/** A move in Content, with whole paths */
static FAssetMove MakeMove(const MAuthoringTestProject& Project, FStringView Before, FStringView After, EAssetMoveType Type)
{
    return FAssetMove(LPathLibrary::Combine(Project.Content, Before), LPathLibrary::Combine(Project.Content, After), Type);
}

TEST_CASE("A move that a crash cuts off at any point is taken back at the next start")
{
    // Cut off before anything moved, after each file, and after all of them
    for (int32 Cut = 0; Cut <= 2; ++Cut)
    {
        CAPTURE(Cut);
        MAuthoringTestProject Project;
        const FAssetId First = WriteData(Project, "First.asset");
        const FAssetId Second = WriteData(Project, "Second.asset");
        const TArray<FAssetMove> Moves = {MakeMove(Project, "First.asset", "To/First.asset", EAssetMoveType::File),
            MakeMove(Project, "Second.asset", "To/Second.asset", EAssetMoveType::File)};
        REQUIRE(LAssetChangeFileLibrary::Write(Project.Content, Moves).IsOk());
        static constexpr FStringView Files[] = {"First.asset", "Second.asset"};
        for (int32 Index = 0; Index < Cut; ++Index)
        {
            MoveInContent(Project, Files[Index], LPathLibrary::Combine("To", Files[Index]));
        }
        Restart(Project);
        CHECK(GetPlace(Project, First) == "First.asset");
        CHECK(GetPlace(Project, Second) == "Second.asset");

        // The record is gone, so the same move can be made
        REQUIRE(Project.Run("asset.move First,Second --folder=To").IsOk());
        Restart(Project);
        CHECK(GetPlace(Project, First) == "To/First.asset");
        CHECK(GetPlace(Project, Second) == "To/Second.asset");
    }
}

TEST_CASE("A folder moves, and is deleted and brought back, with everything in it")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Data/Deep/Speeds.asset");
    REQUIRE(Project.Run("folder.create Empty").IsOk());
    CHECK(Project.Run("folder.create Empty").IsError());
    REQUIRE(Project.Run("folder.move Data --to=Empty/Data").IsOk());
    CHECK(GetPlace(Project, Id) == "Empty/Data/Deep/Speeds.asset");
    CHECK(Project.Run("folder.move Empty --to=Empty/Data/Empty").IsError());
    REQUIRE(Project.Run("folder.delete Empty").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
    REQUIRE(Project.Run("asset.undo").IsOk());
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Id) == "Data/Deep/Speeds.asset");
    CHECK(Project.Run("folder.move Prefabs/Rock --to=Stone").IsError());
    CHECK(Project.Run("folder.delete Content").IsError());
}

#if defined(_WIN32)
#endif
